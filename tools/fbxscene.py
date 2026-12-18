"""Interpreta um FBX (Blender/Quaternius): malhas, materiais, esqueleto, skin e animacoes."""
import numpy as np
import fbxbin

TICKS = 46186158000.0


def euler_xyz(deg):
    x, y, z = np.radians(deg)
    cx, sx, cy, sy, cz, sz = np.cos(x), np.sin(x), np.cos(y), np.sin(y), np.cos(z), np.sin(z)
    Rx = np.array([[1, 0, 0], [0, cx, -sx], [0, sx, cx]])
    Ry = np.array([[cy, 0, sy], [0, 1, 0], [-sy, 0, cy]])
    Rz = np.array([[cz, -sz, 0], [sz, cz, 0], [0, 0, 1]])
    return Rz @ Ry @ Rx


def trs(t, r, s, pre=(0, 0, 0)):
    M = np.eye(4)
    M[:3, :3] = euler_xyz(pre) @ euler_xyz(r) @ np.diag(s)
    M[:3, 3] = t
    return M


class Scene:
    def __init__(self, path):
        self.root, self.ver = fbxbin.load(path)
        objs = self.root.find("Objects")
        self.obj = {}
        for o in objs.children:
            self.obj[o.props[0]] = o
        self.children_of = {}   # pai -> [(filho, prop)]
        self.parents_of = {}    # filho -> [(pai, prop)]
        for c in self.root.find("Connections").children:
            kind, child, parent = c.props[0], c.props[1], c.props[2]
            prop = c.props[3] if len(c.props) > 3 else None
            self.children_of.setdefault(parent, []).append((child, prop))
            self.parents_of.setdefault(child, []).append((parent, prop))

        # modelos (ossos, malhas, nulls)
        self.models = {i: o for i, o in self.obj.items() if o.name == "Model"}
        self.model_parent = {}
        for i in self.models:
            for p, _ in self.parents_of.get(i, []):
                if p in self.models:
                    self.model_parent[i] = p
        self.rest = {}
        for i, m in self.models.items():
            P = fbxbin.props70(m)
            t = P.get("Lcl Translation", [0, 0, 0])
            r = P.get("Lcl Rotation", [0, 0, 0])
            s = P.get("Lcl Scaling", [1, 1, 1])
            pre = P.get("PreRotation", [0, 0, 0])
            self.rest[i] = (np.array(t, float), np.array(r, float), np.array(s, float), np.array(pre, float))

    def bind_pose(self):
        if not hasattr(self, "_pose"):
            self._pose = {}
            for o in self.obj.values():
                if o.name == "Pose":
                    for pn in o.findall("PoseNode"):
                        self._pose[pn.find("Node").props[0]] = pn.find("Matrix").props[0].reshape(4, 4).T
        return self._pose

    def bind_global(self, i):
        P = self.bind_pose()
        if i in P:
            return P[i]
        p = self.model_parent.get(i)
        L = self.local(i)
        return L if p is None else self.bind_global(p) @ L

    def name(self, i):
        return self.obj[i].props[1].split("\x00")[0]

    # ---------- transformacoes ----------
    def local(self, i, anim=None, t=0.0):
        T, R, S, pre = [x.copy() for x in self.rest[i]]
        if anim is not None and i in anim:
            for prop, curves in anim[i].items():
                tgt = {"Lcl Translation": T, "Lcl Rotation": R, "Lcl Scaling": S}.get(prop)
                if tgt is None:
                    continue
                for ax, (kt, kv) in curves.items():
                    tgt[ax] = np.interp(t, kt, kv)
        return trs(T, R, S, pre)

    def global_m(self, i, anim=None, t=0.0, cache=None):
        if cache is not None and i in cache:
            return cache[i]
        L = self.local(i, anim, t)
        p = self.model_parent.get(i)
        G = L if p is None else self.global_m(p, anim, t, cache) @ L
        if cache is not None:
            cache[i] = G
        return G

    # ---------- animacoes ----------
    def anim_stacks(self):
        out = {}
        for i, o in self.obj.items():
            if o.name != "AnimationStack":
                continue
            nm = o.props[1].split("\x00")[0].split("|")[-1]
            layers = [c for c, _ in self.children_of.get(i, []) if self.obj.get(c) is not None and self.obj[c].name == "AnimationLayer"]
            data = {}
            tmax = 0.0
            for L in layers:
                for cn, _ in self.children_of.get(L, []):
                    node = self.obj.get(cn)
                    if node is None or node.name != "AnimationCurveNode":
                        continue
                    tgt = [(p, pr) for p, pr in self.parents_of.get(cn, []) if p in self.models]
                    if not tgt:
                        continue
                    model, prop = tgt[0]
                    for cv, axp in self.children_of.get(cn, []):
                        curve = self.obj.get(cv)
                        if curve is None or curve.name != "AnimationCurve":
                            continue
                        ax = {"d|X": 0, "d|Y": 1, "d|Z": 2}.get(axp)
                        if ax is None:
                            continue
                        kt = curve.find("KeyTime").props[0].astype(np.float64) / TICKS
                        kv = curve.find("KeyValueFloat").props[0].astype(np.float64)
                        if len(kt):
                            tmax = max(tmax, kt[-1])
                        data.setdefault(model, {}).setdefault(prop, {})[ax] = (kt, kv)
            out[nm] = (data, tmax)
        return out

    # ---------- malhas ----------
    def meshes(self):
        """Lista de (model_id, geom_node, [materiais])."""
        res = []
        for i, m in self.models.items():
            if m.props[2] != "Mesh":
                continue
            geom = None
            mats = []
            for c, _ in self.children_of.get(i, []):
                o = self.obj.get(c)
                if o is None:
                    continue
                if o.name == "Geometry":
                    geom = (c, o)
                elif o.name == "Material":
                    mats.append(c)
            if geom:
                res.append((i, geom[0], geom[1], mats))
        return res

    def material_color(self, mid):
        P = fbxbin.props70(self.obj[mid])
        c = P.get("DiffuseColor", P.get("Diffuse", [0.8, 0.8, 0.8]))
        return np.array(c[:3], float)

    def material_texture(self, mid):
        for c, _ in self.children_of.get(mid, []):
            o = self.obj.get(c)
            if o is not None and o.name == "Texture":
                fn = o.find("RelativeFilename") or o.find("FileName")
                return fn.props[0] if fn else None
        return None

    def skin_for(self, geom_id):
        for c, _ in self.children_of.get(geom_id, []):
            o = self.obj.get(c)
            if o is not None and o.name == "Deformer" and o.props[2] == "Skin":
                clusters = []
                for cl, _ in self.children_of.get(c, []):
                    co = self.obj.get(cl)
                    if co is None or co.name != "Deformer":
                        continue
                    bone = [b for b, _ in self.children_of.get(cl, []) if b in self.models]
                    if not bone:
                        continue
                    idx = co.find("Indexes")
                    w = co.find("Weights")
                    T = co.find("Transform").props[0].reshape(4, 4).T
                    TL = co.find("TransformLink").props[0].reshape(4, 4).T
                    clusters.append(dict(bone=bone[0],
                                         idx=idx.props[0] if idx else np.zeros(0, int),
                                         w=w.props[0] if w else np.zeros(0),
                                         T=T, TL=TL))
                return clusters
        return None


def layer_elem(geom, name):
    e = geom.find(name)
    if e is None:
        return None
    mapping = e.find("MappingInformationType").props[0]
    ref = e.find("ReferenceInformationType").props[0]
    return e, mapping, ref
