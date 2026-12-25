import numpy as np,sys
from scipy import ndimage as nd
from scipy.optimize import least_squares
S=sys.argv[1]; D=np.load(S+'/halb.npy',mmap_mode='r')
r=[]
for z in range(10,D.shape[0],40):
    a=nd.gaussian_filter(np.asarray(D[z]),2); m=a<40
    L,k=nd.label(m)
    if not k: print(z,'kein aussen');continue
    c=np.bincount(L.ravel());c[0]=0;m=L==c.argmax()
    e=m^nd.binary_dilation(m); e[:3]=e[-3:]=False;e[:,:3]=e[:,-3:]=False
    y,x=np.nonzero(e)
    f=least_squares(lambda p:np.hypot(y-p[0],x-p[1])-p[2],[300,290,330],loss='soft_l1')
    Y,X=np.mgrid[:a.shape[0],:a.shape[1]];d=f.x[2]-np.hypot(Y-f.x[0],X-f.x[1])
    pr=[round(float(np.median(a[(d>i)&(d<=i+4)])),0) for i in range(0,100,4)]
    r.append((z,*f.x)); print(z,np.round(f.x,1),len(y),round(float(np.sqrt(np.mean(f.fun**2))),2),pr)
np.save(S+'/rohr.npy',np.array(r))
