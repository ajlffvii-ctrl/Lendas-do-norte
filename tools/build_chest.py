"""Gera src/chest_data.h: bau de madeira escura (CC0, via Poly Pizza)
convertido; base e tampa separadas para animar a abertura.
Uso: python3 build_chest.py <bau.glb> [dir_src]"""
import os,sys
import numpy as np
import gltf
COLORS={'DarkWood':(62,40,28),'Wood':(94,62,40),'Metal':(48,50,64)}
def part(g,node):
    pos,tris,cols=[],[],[]; nv=0
    M=g.globals({})[node]
    for prim in g.j['meshes'][g.j['nodes'][node]['mesh']]['primitives']:
        V=g.acc(prim['attributes']['POSITION']).astype(float)
        P=(np.c_[V,np.ones(len(V))]@M.T)[:,:3]
        I=g.acc(prim['indices']).reshape(-1,3)
        mat=g.j['materials'][prim['material']]['name']
        pos.append(P); tris.append(I+nv); cols.append(np.tile(COLORS.get(mat,(128,128,128)),(len(I),1))); nv+=len(P)
    return np.vstack(pos),np.vstack(tris),np.vstack(cols)
def main():
    g=gltf.GLTF(sys.argv[1]); outdir=sys.argv[2] if len(sys.argv)>2 else 'src'
    base=part(g,1); lid=part(g,2)
    allp=np.vstack([base[0],lid[0]])
    s=1.04/(allp[:,0].max()-allp[:,0].min())
    cx=(allp[:,0].max()+allp[:,0].min())/2; cz=(allp[:,2].max()+allp[:,2].min())/2; y0=allp[:,1].min()
    hinge=np.array([cx,allp[:,1].min()+0.52/s*0+ (lid[0][:,1].min()),allp[:,2].min()])
    out=['/* GERADO por tools/build_chest.py (bau CC0 via Poly Pizza). Nao editar a mao. */']
    for name,(pos,tri,col) in [('base',base),('lid',lid)]:
        p=pos.copy(); p[:,0]=(p[:,0]-cx)*s; p[:,2]=(p[:,2]-cz)*s; p[:,1]=(p[:,1]-y0)*s
        if name=='lid': p[:,1]-=0.45; p[:,2]+=0.35
        v=p[tri].reshape(-1,3); c=np.repeat(col,3,axis=0)
        out.append('static const float chest_%s_pos[%d] = { %s };'%(name,len(v)*3,', '.join(('%.4gf'%x if '.' in '%.4g'%x or 'e' in '%.4g'%x else '%.4g.0f'%x) for x in v.ravel())))
        out.append('static const unsigned char chest_%s_col[%d] = { %s };'%(name,len(c)*3,', '.join(str(int(x)) for x in c.ravel())))
        print(name,len(tri),'tris altura',round(p[:,1].max(),2))
    open(os.path.join(outdir,'chest_data.h'),'w').write('\n'.join(out)+'\n')
if __name__=='__main__': main()
