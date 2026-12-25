import sys,numpy as np
from scipy.spatial import cKDTree
from scipy.optimize import minimize
S=sys.argv[1];d=np.load(S+'/netz_kopf.npz');v=d['v'];f=d['f']
r=np.random.default_rng(0);q=v[r.choice(len(v),60000,False)]
# Kapsel: Fühler und Hals weglassen: Punkte nahe der Mitte
for _ in range(8):
    c=np.median(q,0);e=np.linalg.norm(q-c,axis=1);q=q[e<np.percentile(e,97.5) if e.max()>620 else e<1e9]
print(c,len(q),q.min(0),q.max(0))
t=cKDTree(q);p=q[::12]
def ko(x):
    n=np.array([np.cos(x[0])*np.cos(x[1]),np.sin(x[0])*np.cos(x[1]),np.sin(x[1])]);s=p-2*((p-c)@n-x[2])[:,None]*n
    return np.minimum(t.query(s)[0],60).mean()
be=min(((ko((a,b,0)),a,b) for a in np.arange(0,np.pi,.2) for b in np.arange(-1.5,1.51,.2)))
o=minimize(ko,(be[1],be[2],0),method='Nelder-Mead',options=dict(xatol=1e-4,fatol=1e-3,initial_simplex=np.array([(be[1],be[2],0),(be[1]+.1,be[2],0),(be[1],be[2]+.1,0),(be[1],be[2],20)])))
x=o.x;n=np.array([np.cos(x[0])*np.cos(x[1]),np.sin(x[0])*np.cos(x[1]),np.sin(x[1])]);m=c+n*x[2]
w=np.linalg.svd((q-m)-((q-m)@n)[:,None]*n,full_matrices=False)[2]
if np.linalg.det(np.stack([n,w[1],w[0]]))<0:n=-n
print('Spiegelfehler um',o.fun,'Ebene',n,'Mitte',m)
# längste Achse in der Ebene = von hinten nach vorn (ungefähr)
w=q-m;w=w-(w@n)[:,None]*n;u,s,vt=np.linalg.svd(w-w.mean(0),full_matrices=False);print(s,vt)
np.savez(S+'/achse.npz',n=n,m=m,a=vt[0],b=vt[1])
