"""Extrai triangulos coloridos + pesos de osso de um FBX, e gera previas."""
import os
import numpy as np
from PIL import Image, ImageDraw
import fbxscene
from fbxscene import layer_elem


def _tex_cache():
    cache = {}

    def get(path):
        if path not in cache:
            cache[path] = np.asarray(Image.open(path).convert("RGB")).astype(np.float32) if path and os.path.exists(path) else None
        return cache[path]
    return get


_tex = _tex_cache()


def sample(img, uv):
    h, w, _ = img.shape
    u = (uv[0] % 1.0) * (w - 1)
    v = (1.0 - (uv[1] % 1.0)) * (h - 1)
    return img[int(round(v)), int(round(u))]


def extract(sc, texdir=None, tex_override=None, tex_for=None):
    """Retorna dict com: pos (N,3) em pose de bind global, tris (M,3), cols (M,3) 0..255,
       bones [(bone_id, nome)], wb (N,2) indices de osso, ww (N,2) pesos."""
    all_pos, all_tris, all_cols, all_w = [], [], [], []
    bone_list = []
    bone_index = {}

    def bidx(b):
        if b not in bone_index:
            bone_index[b] = len(bone_list)
            bone_list.append(b)
        return bone_index[b]

    base = 0
    for mid, gid, geom, mats in sc.meshes():
        V = geom.find("Vertices").props[0].reshape(-1, 3).astype(np.float64)
        PI = geom.find("PolygonVertexIndex").props[0]
        nv = len(V)

        # cores dos materiais
        mat_cols, mat_tex = [], []
        for m in mats:
            mat_cols.append(sc.material_color(m) * 255.0)
            t = sc.material_texture(m)
            if tex_for:
                t = tex_for(sc.name(mid))
            elif tex_override:
                t = tex_override
            elif t and texdir:
                t = os.path.join(texdir, os.path.basename(t.replace("\\", "/")))
            mat_tex.append(_tex(t) if t else None)
        if not mat_cols:
            mat_cols, mat_tex = [np.array([200, 200, 200.0])], [None]

        uvl = layer_elem(geom, "LayerElementUV")
        uv_arr = uv_idx = None
        if uvl:
            e, mp, rf = uvl
            uv_arr = e.find("UV").props[0].reshape(-1, 2)
            if rf == "IndexToDirect":
                uv_idx = e.find("UVIndex").props[0]
        mtl = layer_elem(geom, "LayerElementMaterial")
        mat_of_poly = None
        if mtl:
            e, mp, rf = mtl
            arr = e.find("Materials").props[0]
            mat_of_poly = arr if mp == "ByPolygon" else None
            if mp == "AllSame":
                mat_of_poly = np.full(len(PI), arr[0])

        # pose de bind: skin (Transform) ou matriz global do modelo
        clusters = sc.skin_for(gid)
        Mbind = sc.bind_global(mid)
        Vw = (np.c_[V, np.ones(nv)] @ Mbind.T)[:, :3]

        # pesos
        wl = [[] for _ in range(nv)]
        if clusters:
            for cl in clusters:
                b = bidx(cl["bone"])
                for vi, w in zip(cl["idx"], cl["w"]):
                    if w > 0.001:
                        wl[vi].append((w, b))
        else:
            # malha rigida presa a um osso (ou a raiz)
            par = sc.model_parent.get(mid)
            b = bidx(par if par is not None else mid)
            for vi in range(nv):
                wl[vi].append((1.0, b))
        wb = np.zeros((nv, 2), int)
        ww = np.zeros((nv, 2))
        for vi in range(nv):
            lst = sorted(wl[vi], reverse=True)[:2] or [(1.0, bidx(mid))]
            s = sum(w for w, _ in lst)
            for k, (w, b) in enumerate(lst):
                wb[vi, k] = b
                ww[vi, k] = w / s
            if len(lst) == 1:
                wb[vi, 1] = wb[vi, 0]

        # triangulos em leque
        poly, corner, pidx = [], 0, 0
        for k, v in enumerate(PI):
            poly.append((v if v >= 0 else ~v, k))
            if v < 0:
                mi = int(mat_of_poly[pidx]) if mat_of_poly is not None and pidx < len(mat_of_poly) else 0
                mi = min(mi, len(mat_cols) - 1)
                for j in range(1, len(poly) - 1):
                    tri = [poly[0], poly[j], poly[j + 1]]
                    col = mat_cols[mi]
                    img = mat_tex[mi]
                    if img is not None and uv_arr is not None:
                        cs = []
                        for _, ck in tri:
                            ui = uv_idx[ck] if uv_idx is not None else ck
                            cs.append(sample(img, uv_arr[ui]))
                        u3 = [uv_arr[uv_idx[ck] if uv_idx is not None else ck] for _, ck in tri]
                        cs.append(sample(img, np.mean(u3, axis=0)))
                        col = np.median(np.array(cs), axis=0)
                    all_tris.append([base + tri[0][0], base + tri[1][0], base + tri[2][0]])
                    all_cols.append(col)
                poly = []
                pidx += 1
        all_pos.append(Vw)
        all_w.append((wb, ww))
        base += nv

    pos = np.vstack(all_pos)
    wb = np.vstack([a for a, _ in all_w])
    ww = np.vstack([b for _, b in all_w])
    return dict(pos=pos, tris=np.array(all_tris), cols=np.clip(np.array(all_cols), 0, 255),
                bones=bone_list, wb=wb, ww=ww)


def preview(pos, tris, cols, path, views=((0, 0), (90, 0), (180, 0)), size=300):
    """Previa por pintor (ordenacao por profundidade), 3 vistas lado a lado."""
    img = Image.new("RGB", (size * len(views), size), (150, 170, 190))
    d = ImageDraw.Draw(img)
    lo, hi = pos.min(0), pos.max(0)
    ctr = (lo + hi) / 2
    sc = size * 0.9 / max(hi - lo)
    L = np.array([0.4, 0.7, 0.6]); L /= np.linalg.norm(L)
    for k, (yaw, pitch) in enumerate(views):
        a = np.radians(yaw)
        R = np.array([[np.cos(a), 0, np.sin(a)], [0, 1, 0], [-np.sin(a), 0, np.cos(a)]])
        P = (pos - ctr) @ R.T
        tri = P[tris]
        n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
        nn = n / (np.linalg.norm(n, axis=1, keepdims=True) + 1e-9)
        order = np.argsort(tri[:, :, 2].mean(1))  # z menor = mais longe (camera em +z olhando -z)
        for t in order:
            if nn[t, 2] <= 0:
                continue
            sh = 0.5 + 0.6 * max(0, nn[t] @ L)
            c = tuple(int(min(255, x * sh)) for x in cols[t])
            pts = [(k * size + size / 2 + p[0] * sc, size / 2 - p[1] * sc) for p in tri[t]]
            d.polygon(pts, fill=c)
    img.save(path)
