import numpy as np,sys,re
from scipy import ndimage as nd
from skimage.morphology import skeletonize
S=sys.argv[1]
src=open('teil.py').read();a=src.index('def umgeben');b=src.index('U=umgeben');exec(src[a:b])
D=np.load(S+'/halb.npy',mmap_mode='r');n=[s//2*2 for s in D.shape]
Q=np.stack([np.asarray(D[z:z+2,:n[1],:n[2]]).reshape(2,n[1]//2,2,n[2]//2,2).max((0,2,4)) for z in range(0,n[0],2)])   # Maximum: dünner Panzer bleibt sichtbar
m=np.stack([np.asarray(D[z:z+2,:n[1],:n[2]]).reshape(2,n[1]//2,2,n[2]//2,2).mean((0,2,4)) for z in range(0,n[0],2)])
R=np.load(S+'/rohr.npy');z=np.arange(Q.shape[0])*2+.5;p=[np.polyval(np.polyfit(R[:,0],R[:,i],2),z) for i in (1,2,3)];Y,X=np.mgrid[:Q.shape[1],:Q.shape[2]]*2+.5
I=np.stack([p[2][k]-np.hypot(Y-p[0][k],X-p[1][k])>54 for k in range(len(z))])
M=((Q+m)/2>98)&I;L,k=nd.label(M,np.ones((3,3,3)));c=np.bincount(L.ravel());c[0]=0;M=L==c.argmax()
U=umgeben(M,2);s=nd.generate_binary_structure(3,1);H=nd.binary_closing(np.pad(M,3),s,iterations=2)[3:-3,3:-3,3:-3]
L,k=nd.label(~H&(U<.9));K=L!=L[0,150,150];L,k=nd.label(K);c=np.bincount(L.ravel());c[0]=0;K=L==c.argmax()
E=nd.distance_transform_edt(K);print(K.sum(),E.max())
np.savez_compressed(S+'/viertel.npz',K=K,E=E.astype(np.float32))
sk=skeletonize(K);q=np.argwhere(sk);print(len(q));np.savez(S+'/skel.npz',p=q,r=E[sk])
