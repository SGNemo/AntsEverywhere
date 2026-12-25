# volle Auflösung für einen Ausschnitt: teil.py S name z0 z1 y0 y1 x0 x1 (halbe Voxel) schwelle schluss glatt
import numpy as np,sys,time
from scipy import ndimage as nd
from skimage import measure
S,name=sys.argv[1:3];k=[int(a)*2 for a in sys.argv[3:9]];T,C,g=float(sys.argv[9]),int(sys.argv[10]),float(sys.argv[11])
UG=float(__import__("os").environ.get("UG",".93"));t0=time.time()
V=np.load(S+'/vol.npy',mmap_mode='r')[k[0]:k[1],k[2]:k[3],k[4]:k[5]].astype(np.float32)
R=np.load(S+'/rohr.npy');z=np.arange(V.shape[0]);zz=(z+k[0])/2;p=[np.polyval(np.polyfit(R[:,0],R[:,i],2),zz) for i in (1,2,3)]
Y,X=np.mgrid[:V.shape[1],:V.shape[2]];Y=(Y+k[2])/2;X=(X+k[4])/2
I=np.stack([p[2][i]-np.hypot(Y-p[0][i],X-p[1][i])>53 for i in z])
G=nd.gaussian_filter(V,g);M=(G>T)&I
s=nd.generate_binary_structure(3,1)
L,n=nd.label(M);c=np.bincount(L.ravel());c[0]=0;M=(c>800)[L]
# Innen/Außen: Strahlen in viele Richtungen auf grobem Raster; was fast rundum Panzer sieht, ist innen (der Panzer hat offene Stellen an Mund und Gelenken)
def umgeben(M,q=4):
    h=[a//q*q for a in M.shape];m=M[:h[0],:h[1],:h[2]].reshape(h[0]//q,q,h[1]//q,q,h[2]//q,q).max((1,3,5))
    r=int(np.linalg.norm(m.shape)/2)+2;m=np.pad(m,[((2*r-a)//2,2*r-a-(2*r-a)//2) for a in m.shape]).astype(np.float32);off=[(2*r-a//q)//2 for a in h]
    from scipy.spatial.transform import Rotation
    su=np.zeros(m.shape,np.float32);n=0;ce=(np.array(m.shape)-1)/2
    for w in (None,(35,20,10),(-25,40,55),(60,-30,25),(15,70,-40)):
        Q=np.eye(3) if w is None else Rotation.from_euler('xyz',w,degrees=True).as_matrix()
        b=m if w is None else nd.affine_transform(m,Q,ce-Q@ce,order=1)
        b=b>.3;tr=np.zeros(b.shape,np.float32)
        for ax in range(3):
            tr+=np.maximum.accumulate(b,ax);tr+=np.flip(np.maximum.accumulate(np.flip(b,ax),ax),ax);n+=2
        su+=tr if w is None else nd.affine_transform(tr,Q.T,ce-Q.T@ce,order=1)
    su=su[off[0]:off[0]+h[0]//q,off[1]:off[1]+h[1]//q,off[2]:off[2]+h[2]//q]/n
    a=nd.zoom(su,q,order=1,grid_mode=True,mode='nearest');return np.pad(a,[(0,x-y) for x,y in zip(M.shape,a.shape)],mode='edge')
U=umgeben(M);H=np.pad(M,C+2);H=nd.distance_transform_edt(~H)<=C;H=nd.distance_transform_edt(H)>C;H=H[C+2:-C-2,C+2:-C-2,C+2:-C-2]
A=~H&(U<UG);L,n=nd.label(A);ra=np.unique(np.concatenate([L[0].ravel(),L[-1].ravel(),L[:,0].ravel(),L[:,-1].ravel(),L[:,:,0].ravel(),L[:,:,-1].ravel()]));c=np.bincount(L.ravel());c[0]=0
K=L!=c.argmax()
L,n=nd.label(K);c=np.bincount(L.ravel());c[0]=0;K=L==c.argmax()
E=nd.gaussian_filter(nd.distance_transform_edt(K).astype(np.float32),1.2)       # weich nach innen auffüllen, damit die Oberfläche nur vom Panzer selbst kommt
F=np.maximum(np.where(nd.binary_dilation(K,s,iterations=2),G,np.minimum(G,82)),82+110*np.clip((E-2.2)/4,0,1)).astype(np.float32)
F=nd.gaussian_filter(F,.6)
np.save(S+'/feld_%s.npy'%name,F)
v,f,_,_=measure.marching_cubes(np.pad(F,1,constant_values=80),T);v-=1
import fast_simplification as fs
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
n,l=connected_components(coo_matrix((np.ones(len(f)*2),(np.r_[f[:,0],f[:,1]],np.r_[f[:,1],f[:,2]])),shape=(len(v),)*2),False)
m=l==np.bincount(l).argmax();u=np.cumsum(m)-1;v,f=v[m],u[f[m[f[:,0]]]]
if len(f)>1400000:v,f=fs.simplify(v.astype(np.float32),f.astype(np.int32),1-1400000/len(f))
from scipy.sparse import coo_matrix as cm,diags
i=np.r_[f[:,0],f[:,1],f[:,2]];j=np.r_[f[:,1],f[:,2],f[:,0]];W=cm((np.ones(len(i),np.float32),(i,j)),shape=(len(v),)*2).tocsr();W=((W+W.T)>0).astype(np.float32);W=diags(1/np.asarray(W.sum(1)).ravel())@W
for _ in range(int(sys.argv[12]) if len(sys.argv)>12 else 12):
    v=v+.5*(W@v-v);v=v-.52*(W@v-v)
v=(v+np.array(k[::2]))[:,::-1]*2.44
np.savez(S+'/netz_%s.npz'%name,v=v,f=f);print(name,F.shape,len(v),len(f),v.min(0),v.max(0),round(time.time()-t0,1))
