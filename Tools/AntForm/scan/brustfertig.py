import numpy as np,sys,trimesh
import fast_simplification as fs
from scipy.sparse import coo_matrix as cm,diags
S,Z,neig=sys.argv[1],sys.argv[2],float(sys.argv[3]);U=.115
e=np.load(S+'/brust_ebene.npz');n=-e['n'];m=e['m'];d=np.load(S+'/brust_roh.npz');v,f=d['v'],d['f']
a=np.array((1593.,1482,2443))-np.array((1148.,1970,1743));a-=n*(a@n);a/=np.linalg.norm(a);b=np.cross(a,n)            # n x b = a
hu=np.array([(1295,1901,1489),(1656,2027,2030),(1039,1614,2000),(1034,1650,1708),(1089,1688,1458),(1260,2027,2018),(1245,2198,1499)],float)
if ((hu-m)@b).mean()>0:b=-b;n=-n
w=np.radians(neig);a,b=a*np.cos(w)-b*np.sin(w),b*np.cos(w)+a*np.sin(w)
B=np.stack([n,b,a]);print('det',np.linalg.det(B))
P=lambda x:(np.asarray(x)-m)@B.T/1000*U
p=P(v);print('roh',p.min(0).round(3),p.max(0).round(3));o=np.array([0,np.percentile(p[:,1],55),(p[:,2].max()+p[:,2].min())/2])
i=np.r_[f[:,0],f[:,1],f[:,2]];j=np.r_[f[:,1],f[:,2],f[:,0]];W=cm((np.ones(len(i),np.float32),(i,j)),shape=(len(v),)*2).tocsr();W=((W+W.T)>0).astype(np.float32);W=diags(1/np.asarray(W.sum(1)).ravel())@W
for _ in range(25):p=p+.5*(W@p-p);p=p-.515*(W@p-p)
p-=o;q,f=fs.simplify(p.astype(np.float32),f.astype(np.int32),1-260000/len(f))
M=trimesh.Trimesh(q,f,process=False);N=np.array(M.vertex_normals)
if (N*(q-q.mean(0))).sum()<0:N=-N;f=f[:,::-1]
print('Hüften');[print(r.round(4)) for r in P(hu)-o];print('Hals',(P((1593,1482,2443))-o).round(4),'Stiel',(P((1148,1970,1743))-o).round(4))
print(len(q),q.min(0).round(3),q.max(0).round(3))
np.savez_compressed(Z+'/BrustA.npz',v=q,n=(N*32000).astype(np.int16),f=f.astype(np.int32),hueften=(P(hu)-o).astype(np.float32),hals=(P((1593,1482,2443))-o).astype(np.float32),stiel=(P((1148,1970,1743))-o).astype(np.float32))
np.savez(S+'/pr_Brust.npz',v=q*10000,f=f)
