"""Leitor minimo de FBX binario (versoes 7.x)."""
import struct, zlib
import numpy as np


class Node:
    __slots__ = ("name", "props", "children")

    def __init__(self, name, props, children):
        self.name, self.props, self.children = name, props, children

    def find(self, name):
        for c in self.children:
            if c.name == name:
                return c
        return None

    def findall(self, name):
        return [c for c in self.children if c.name == name]

    def __repr__(self):
        return f"Node({self.name}, {[p if not isinstance(p, np.ndarray) else f'arr{p.shape}' for p in self.props][:4]})"


_ARR = {b"f": ("<f4", 4), b"d": ("<f8", 8), b"l": ("<i8", 8), b"i": ("<i4", 4), b"b": ("<u1", 1)}


def _read_prop(buf, off):
    t = buf[off:off + 1]
    off += 1
    if t == b"Y":
        return struct.unpack_from("<h", buf, off)[0], off + 2
    if t == b"C":
        return buf[off] != 0, off + 1
    if t == b"I":
        return struct.unpack_from("<i", buf, off)[0], off + 4
    if t == b"F":
        return struct.unpack_from("<f", buf, off)[0], off + 4
    if t == b"D":
        return struct.unpack_from("<d", buf, off)[0], off + 8
    if t == b"L":
        return struct.unpack_from("<q", buf, off)[0], off + 8
    if t in (b"S", b"R"):
        n = struct.unpack_from("<I", buf, off)[0]
        off += 4
        data = bytes(buf[off:off + n])
        if t == b"S":
            data = data.decode("utf-8", "replace")
        return data, off + n
    if t in _ARR:
        n, enc, clen = struct.unpack_from("<III", buf, off)
        off += 12
        raw = bytes(buf[off:off + clen])
        if enc == 1:
            raw = zlib.decompress(raw)
        dt, _ = _ARR[t]
        return np.frombuffer(raw, dtype=dt, count=n).copy(), off + clen
    raise ValueError(f"tipo desconhecido {t} em {off}")


def _read_node(buf, off, v64):
    if v64:
        end, nprops, plen = struct.unpack_from("<QQQ", buf, off)
        off += 24
    else:
        end, nprops, plen = struct.unpack_from("<III", buf, off)
        off += 12
    nlen = buf[off]
    off += 1
    if end == 0:
        return None, off + nlen
    name = bytes(buf[off:off + nlen]).decode()
    off += nlen
    props = []
    for _ in range(nprops):
        p, off = _read_prop(buf, off)
        props.append(p)
    children = []
    while off < end:
        c, off2 = _read_node(buf, off, v64)
        if c is None:
            off = off2
            break
        children.append(c)
        off = off2
    return Node(name, props, children), end


def load(path):
    buf = memoryview(open(path, "rb").read())
    assert bytes(buf[:20]) == b"Kaydara FBX Binary  "
    ver = struct.unpack_from("<I", buf, 23)[0]
    v64 = ver >= 7500
    off = 27
    top = []
    while off < len(buf):
        n, off2 = _read_node(buf, off, v64)
        if n is None:
            break
        top.append(n)
        off = off2
    return Node("root", [], top), ver


def props70(node):
    """Le Properties70 -> dict nome -> lista de valores."""
    out = {}
    p = node.find("Properties70") if node is not None else None
    if p is None:
        return out
    for P in p.findall("P"):
        out[P.props[0]] = P.props[4:]
    return out
