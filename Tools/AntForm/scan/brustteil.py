import numpy as np,sys
from scipy import ndimage as nd
from skimage.segmentation import watershed
from scipy.sparse import coo_matrix as cm
from scipy.sparse.csgraph import connected_components
S=sys.argv[1]
q=np.load(S+'/viertel.npz');K=q['K'].copy()
Z,Y,X=np.mgrid[:K.shape[0],:K.shape[1],:K.shape[2]]*9.76+4.9
K[Z>2429]=False;E=nd.distance_transform_edt(K);Eg=nd.gaussian_filter(E,1.5)
M=np.zeros(K.shape,np.int32);L,n=nd.label(E>14);o=nd.find_objects(L);c=np.bincount(L.ravel())
print([(i+1,int(c[i+1]),tuple(int((s.start+s.stop)/2*9.76) for s in o[i][::-1])) for i in np.argsort(-c[1:])[:8]])
gm=np.array([(640,2200,2000)]);g=L[int(2000/9.76),int(2200/9.76),int(640/9.76)];print('Leib',g)
M[L==g]=1
for i in range(1,n+1):
    if i!=g and c[i]>5:M[L==i]=2
ws=watershed(-Eg,M,mask=E>7);T=ws==2;print(T.sum(),[ (int(a.min()*9.76),int(a.max()*9.76)) for a in np.nonzero(T)[::-1]])
D=nd.distance_transform_edt(~T);G=watershed(-Eg,np.where(ws>0,ws,0),mask=K)
R=(G==2)&(D<11.5);L,n=nd.label(R);c=np.bincount(L.ravel());c[0]=0;R=L==c.argmax()
np.save(S+'/brustmaske.npy',R)
d=np.load(S+'/netz_brust.npz');v,f=d['v'],d['f'];w=nd.binary_dilation(R,iterations=2)
i=np.clip((v[:,::-1]/9.76).astype(int),0,np.array(K.shape)-1);k=w[i[:,0],i[:,1],i[:,2]]&(G[i[:,0],i[:,1],i[:,2]]!=1)
f=f[k[f].all(1)];u=np.unique(f);m=np.zeros(len(v),int);m[u]=np.arange(len(u));v,f=v[u],m[f]
nn,l=connected_components(cm((np.ones(len(f)*2),(np.r_[f[:,0],f[:,1]],np.r_[f[:,1],f[:,2]])),shape=(len(v),)*2),False);k=l==np.bincount(l).argmax();m=np.cumsum(k)-1;v,f=v[k],m[f[k[f[:,0]]]]
np.savez(S+'/brust_roh.npz',v=v,f=f);print(len(v),v.min(0),v.max(0))
