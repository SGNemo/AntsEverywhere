import numpy as np,sys
from scipy.sparse import coo_matrix as cm
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree
from scipy.optimize import minimize
S=sys.argv[1];d=np.load(S+'/brust_roh.npz');v,f=d['v'],d['f']
e=np.sort(np.r_[f[:,[0,1]],f[:,[1,2]],f[:,[2,0]]],1);u,c=np.unique(e,axis=0,return_counts=True);b=u[c==1]
n,l=connected_components(cm((np.ones(len(b)),(b[:,0],b[:,1])),shape=(len(v),)*2),False);w=np.unique(b);r=[]
for k in np.unique(l[w]):
    i=w[l[w]==k]
    if len(i)>40:r.append((len(i),v[i].mean(0).round().tolist(),float(np.linalg.norm(v[i]-v[i].mean(0),axis=1).mean().round())))
r.sort(reverse=True);[print(x) for x in r]
g=np.random.default_rng(0);q=v[g.choice(len(v),40000,False)];t=cKDTree(q);p=q[::10];m0=np.median(q,0)
def nv(x):return np.array([np.cos(x[0])*np.cos(x[1]),np.sin(x[0])*np.cos(x[1]),np.sin(x[1])])
def ko(x):
    n=nv(x);s=p-2*((p-m0)@n-x[2])[:,None]*n;h=np.sort(np.minimum(t.query(s)[0],150));return h[:int(len(h)*.6)].mean()
L=sorted((ko((a,b,c)),a,b,c) for a in np.arange(0,np.pi,.2) for b in np.arange(-1.4,1.41,.2) for c in (-80,0,80));out=[]
for k in L[:6]:
    o=minimize(ko,k[1:],method='Nelder-Mead',options=dict(initial_simplex=np.array([k[1:],np.add(k[1:],(.12,0,0)),np.add(k[1:],(0,.12,0)),np.add(k[1:],(0,0,30))]),maxiter=150));out.append((o.fun,nv(o.x),o.x[2]))
out.sort(key=lambda a:a[0]);[print(round(a[0],2),a[1].round(3),round(a[2],1)) for a in out]
n=out[0][1];m=m0+n*out[0][2];print('Mitte',m,'Hals->Ebene',(np.array((1621.,1518,2429))-m)@n,'Kopfachse n',np.load(S+'/achse.npz')['n'])
np.savez(S+'/brust_ebene.npz',n=n,m=m)
