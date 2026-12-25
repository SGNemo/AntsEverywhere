# Kopf aus dem Scan -> Teil-Achsen des Films (x Seite, y oben, z vorn), Fühlerstummel weg, Augenmaske
import numpy as np,sys,trimesh
import fast_simplification as fs
from scipy.sparse import coo_matrix as cm,diags
from scipy.sparse.csgraph import connected_components
S,Z=sys.argv[1:3];U=.115
q=np.load(S+'/achse.npz');B=np.stack([q['n'],q['b'],q['a']]);assert np.linalg.det(B)>0
d=np.load(S+'/netz_kopf.npz');v=(d['v']-q['m'])@B.T/1000;f=d['f']
def putzen(v,f,weg):
    k=~weg;f=f[k[f].all(1)];u=np.unique(f);m=np.zeros(len(v),int);m[u]=np.arange(len(u));v,f=v[u],m[f]
    n,l=connected_components(cm((np.ones(len(f)*2),(np.r_[f[:,0],f[:,1]],np.r_[f[:,1],f[:,2]])),shape=(len(v),)*2),False);k=l==np.bincount(l).argmax();m=np.cumsum(k)-1;return v[k],m[f[k[f[:,0]]]]
from scipy.spatial import cKDTree
# Mittellinien der Schäfte (Ergebnis des Querschnitt-Laufs), Schnitt kurz hinter dem Gelenk
SCH=dict(L=[(.198,.288,-.010),(.217,.302,-.043),(.235,.312,-.077),(.256,.319,-.111),(.277,.322,-.145),(.305,.322,-.186),(.36,.318,-.262),(.42,.30,-.345),(.50,.27,-.45)],R=[(-.250,.259,-.056),(-.27,.261,-.079),(-.296,.255,-.109),(-.323,.247,-.137),(-.358,.232,-.171),(-.42,.20,-.225),(-.48,.17,-.28),(-.56,.12,-.34)])
weg=np.zeros(len(v),bool)
for k,p in SCH.items():
    p=np.array(p);p[0]=p[0]-(p[1]-p[0])/np.linalg.norm(p[1]-p[0])*(.030 if k=='L' else .040);SCH[k]=p;s=np.r_[0,np.cumsum(np.linalg.norm(np.diff(p,axis=0),axis=1))];x=np.arange(0,s[-1],.004);c=np.stack([np.interp(x,s,p[:,i]) for i in range(3)],1);t=p[1]-p[0];t/=np.linalg.norm(t)
    weg|=(cKDTree(c).query(v)[0]<np.interp((v-p[0])@t,[0,.03],[.031,.041]))&((v-p[0])@t>0)
# Hals: hinten unten abschneiden (Loch sitzt im Schatten hinter dem Kopf)
hals=(v[:,1]<-.17)&(v[:,2]<-.20)&(np.abs(v[:,0])<.24); 
v,f=putzen(v,f,weg);print('nach Schnitt',len(v),v.min(0).round(3),v.max(0).round(3))
def glatt(v,f,n,w):
    i=np.r_[f[:,0],f[:,1],f[:,2]];j=np.r_[f[:,1],f[:,2],f[:,0]];W=cm((np.ones(len(i),np.float32),(i,j)),shape=(len(v),)*2).tocsr();W=((W+W.T)>0).astype(np.float32);W=diags(1/np.asarray(W.sum(1)).ravel())@W
    for _ in range(n):
        v=v+.5*w[:,None]*(W@v-v);v=v-.515*w[:,None]*(W@v-v)
    return v
# Augen: Lage aus den Seitenansichten
aug=np.zeros(len(v));mi=[]
for sd in (1,-1):
    r=np.array([sd,.12,.35]);r/=np.linalg.norm(r);sx=np.cross([0,1,0],r);sx/=np.linalg.norm(sx);u=np.cross(r,sx)
    # Blick des Kontrollbilds war gespiegelt: nach vorn versetzt, etwas über der Mitte
    X,Y=(v@sx),(v@u);cx=float(sys.argv[3])*sd;cy=.070;w=np.radians(-float(sys.argv[4]))*sd
    x,y=X-cx,Y-cy;a,b=x*np.cos(w)+y*np.sin(w),-x*np.sin(w)+y*np.cos(w);e=np.sqrt((a/.103)**2+(b/.073)**2);e=np.where(v@r>.15,e,9)
    aug=np.maximum(aug,np.clip((1.06-e)/.10,0,1));j=e<.2;mi.append(v[j].mean(0));print('Auge',sd,v[j].mean(0).round(3),j.sum())
v=glatt(v,f,40,1-.92*np.clip(aug*1.5,0,1))
v2,f2=fs.simplify(v.astype(np.float32),f.astype(np.int32),max(0,1-520000/len(f)))
aug=aug[cKDTree(v).query(v2)[1]];M=trimesh.Trimesh(v2,f2,process=False);n=np.array(M.vertex_normals)
if M.volume<0:f2=f2[:,::-1];n=-n
o=np.array([0,(v2[:,1].max()+np.percentile(v2[:,1],8))/2,v2[:,2].min()+.048/U])
print('Versatz',o)
P=lambda x:(np.asarray(x)-o)*U
c=np.zeros((len(v2),4),np.float32);c[:,1]=aug
np.savez_compressed(Z,v=P(v2).astype(np.float32),n=(n*32000).astype(np.int16),f=f2.astype(np.int32),g=(aug*255).astype(np.uint8),fuehler=P([SCH['L'][0],SCH['R'][0]]).astype(np.float32),auge=P(mi).astype(np.float32),o=o,U=U)
print('fertig',len(v2),len(f2),P(v2).min(0).round(4),P(v2).max(0).round(4),P([SCH['L'][0],SCH['R'][0]]).round(4))
np.savez(S+'/kopf_pruef.npz',v=v2*1000,f=f2)
