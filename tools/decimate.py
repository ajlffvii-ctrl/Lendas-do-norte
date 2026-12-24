"""Reducao de malha por colapso de arestas (QEM, half-edge collapse).
Preserva bordas, costuras de cor e juntas do esqueleto."""
import heapq
import numpy as np


def decimate(pos, tris, cols, wb, ww, target, seam_w=4.0, bone_w=0.6, lock_border=False, return_index=False):
    pos = np.asarray(pos, float)
    tris = [list(t) for t in tris]
    cols = np.asarray(cols, float)
    nv, nf = len(pos), len(tris)
    alive = [True] * nf
    vfaces = [set() for _ in range(nv)]
    for f, t in enumerate(tris):
        for v in t:
            vfaces[v].add(f)

    def plane(f):
        a, b, c = pos[tris[f][0]], pos[tris[f][1]], pos[tris[f][2]]
        n = np.cross(b - a, c - a)
        area = np.linalg.norm(n)
        if area < 1e-12:
            return None, 0.0
        n /= area
        return np.append(n, -n @ a), area * 0.5

    Q = np.zeros((nv, 4, 4))
    scale = np.mean([plane(f)[1] for f in range(nf)]) + 1e-9
    for f in range(nf):
        p, area = plane(f)
        if p is None:
            continue
        K = np.outer(p, p) * area
        for v in tris[f]:
            Q[v] += K

    # arestas: bordas abertas e costuras de cor recebem planos perpendiculares
    edge_faces = {}
    for f, t in enumerate(tris):
        for i in range(3):
            a, b = t[i], t[(i + 1) % 3]
            edge_faces.setdefault((min(a, b), max(a, b)), []).append(f)
    for (a, b), fs in edge_faces.items():
        seam = len(fs) == 1 or (len(fs) >= 2 and np.abs(cols[fs[0]] - cols[fs[1]]).sum() > 40)
        if not seam:
            continue
        for f in fs[:2]:
            p, _ = plane(f)
            if p is None:
                continue
            e = pos[b] - pos[a]
            n = np.cross(e, p[:3])
            ln = np.linalg.norm(n)
            if ln < 1e-12:
                continue
            n /= ln
            pp = np.append(n, -n @ pos[a])
            K = np.outer(pp, pp) * seam_w * scale
            Q[a] += K
            Q[b] += K

    ver = [0] * nv
    removed = [False] * nv
    locked = [False] * nv
    if lock_border:      # vertices da borda aberta nunca saem do lugar
        for (a, b), fs in edge_faces.items():
            if len(fs) == 1:
                locked[a] = locked[b] = True

    def cost(u, v):
        q = Q[u] + Q[v]
        p = np.append(pos[v], 1.0)
        c = p @ q @ p
        # penaliza juntar vertices de ossos diferentes
        if wb[u, 0] != wb[v, 0]:
            c += bone_w * scale * (1.0 + abs(ww[u, 0] - ww[v, 0]))
        return c

    heap = []

    def push(u, v):
        heapq.heappush(heap, (cost(u, v), u, v, ver[u], ver[v]))

    for (a, b) in edge_faces:
        push(a, b)
        push(b, a)

    def flips(u, v):
        for f in vfaces[u]:
            if not alive[f] or v in tris[f]:
                continue
            t = tris[f]
            old = np.cross(pos[t[1]] - pos[t[0]], pos[t[2]] - pos[t[0]])
            nt = [v if x == u else x for x in t]
            new = np.cross(pos[nt[1]] - pos[nt[0]], pos[nt[2]] - pos[nt[0]])
            if np.linalg.norm(new) < 1e-12:
                return True
            if old @ new <= 0.15 * np.linalg.norm(old) * np.linalg.norm(new):
                return True
        return False

    live = sum(alive)
    while live > target and heap:
        c, u, v, vu, vv = heapq.heappop(heap)
        if removed[u] or removed[v] or ver[u] != vu or ver[v] != vv or locked[u]:
            continue
        shared = vfaces[u] & vfaces[v]
        if not shared:
            continue
        if flips(u, v):
            continue
        # colapsa u -> v
        for f in list(vfaces[u]):
            if not alive[f]:
                continue
            if v in tris[f]:
                alive[f] = False
                live -= 1
                for x in tris[f]:
                    vfaces[x].discard(f)
            else:
                tris[f] = [v if x == u else x for x in tris[f]]
                vfaces[v].add(f)
        vfaces[u].clear()
        removed[u] = True
        Q[v] += Q[u]
        ver[v] += 1
        nb = set()
        for f in vfaces[v]:
            nb.update(tris[f])
        nb.discard(v)
        for w in nb:
            ver[w] += 1
        for w in nb:
            push(v, w)
            push(w, v)
            for f in vfaces[w]:
                for x in tris[f]:
                    if x != w:
                        push(w, x)

    keep = [f for f in range(nf) if alive[f]]
    used = sorted({x for f in keep for x in tris[f]})
    remap = {o: i for i, o in enumerate(used)}
    nt = np.array([[remap[x] for x in tris[f]] for f in keep])
    if return_index:
        return pos[used], nt, cols[keep], wb[used], ww[used], np.array(used), np.array(keep)
    return pos[used], nt, cols[keep], wb[used], ww[used]
