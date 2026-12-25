# Glieder aus dem Scan -> gerade Teil-Achsen (z von Gelenk zu Gelenk 0..Länge, y = Seite der Wölbung), Dicke im Maßstab des Kopfes
import numpy as np,sys
from scipy.spatial import cKDTree
from scipy.sparse import coo_matrix as cm
from scipy.sparse.csgraph import connected_components
import trimesh,fast_simplification as fs
from pfad import Wege
S,Z=sys.argv[1:3];U=.115;W=Wege(S)
q=np.load(S+'/achse.npz');B=np.stack([q['n'],q['b'],q['a']])
hals=np.array((-.250+.028,.259,-.056+.028))@B*1000+q['m']            # rechter Schaft, gleicher Schnitt wie am Kopf
g,rg,_,_=W.weg((273,187,234),(343,245,193));Lg=np.r_[0,np.cumsum(np.linalg.norm(np.diff(g,axis=0),axis=1))]
el=g[np.searchsorted(Lg,84)];sp=np.array([[343.,0,0]])
a,ra,_,_=W.weg((150,170,130),(1,113,292));La=np.r_[0,np.cumsum(np.linalg.norm(np.diff(a,axis=0),axis=1))]
hue,knie,fe=np.array((1013.,1732,1454)),np.array((1853.,1342,1278)),None
i=(La>1600)&(La<1760);print([(int(l),int(r),p.round().tolist()) for l,r,p in zip(La[i],ra[i],a[i])][::2])
fe=a[np.searchsorted(La,float(sys.argv[3]) if len(sys.argv)>3 else 1700)]
s,rs,_,_=W.weg((300,163,170),(272,180,238))
ende=np.load(S+'/netz_geisselR.npz')['v'];ende=ende[np.argmax(((ende-g[-1])*(g[-1]-g[-12])).sum(1))]
vor=np.array([(-.250,.259,-.056),(-.27,.261,-.079),(-.296,.255,-.109),(-.323,.247,-.137),(-.358,.232,-.171)])@B*1000+q['m']
print(vor.round(),s[::4].round())
T=dict(Schaft=('schaftR',np.vstack([hals,vor,s[s[:,0]>vor[-1,0]+40],el]),hals,el,.0060,11.,-1,30000),Geissel=('geisselR',np.vstack([g[Lg>84],ende]),el,ende,.0080,11.,1,60000),
 Schenkel=('hueftA',np.vstack([hue,a[(La>40)&(La<800)],knie]),hue,knie,.0100,9.,1,60000),Schiene=('schieneA',np.vstack([knie,a[(La>810)&(La<1690)],fe]),knie,fe,.0082,9.5,1,60000),Fuss=('fussA',np.vstack([fe,a[La>1710]]),fe,a[-1],.0062,13.,-1,50000))
for n,(datei,w,p0,p1,dk,lang,vz,dr) in T.items():
    d=np.load(S+'/netz_%s.npz'%datei);v,f=d['v'],d['f'];L=np.r_[0,np.cumsum(np.linalg.norm(np.diff(w,axis=0),axis=1))];x=np.arange(0,L[-1],4);c=np.stack([np.interp(x,L,w[:,i]) for i in range(3)],1)
    e,j=cKDTree(c).query(v);t=(c[np.minimum(j+4,len(c)-1)]-c[np.maximum(j-4,0)]);s0=j*4.;rmax=np.interp(s0,[0,150],dict(Schaft=(40,58),Geissel=(45,90),Schenkel=(62,125),Schiene=(52,105),Fuss=(60,110))[n])
    t0=c[8]-c[0];t1=c[-1]-c[-9];ue=14                                    # etwas Überstand, damit an den Gelenken keine Lücke bleibt
    k=(e<rmax)&((v-p0)@(t0/np.linalg.norm(t0))>-ue)&(((v-p1)@(t1/np.linalg.norm(t1))<ue)|(n in('Geissel','Fuss')))
    f=f[k[f].all(1)];u=np.unique(f);m=np.zeros(len(v),int);m[u]=np.arange(len(u));v,f=v[u],m[f]
    nn,l=connected_components(cm((np.ones(len(f)*2),(np.r_[f[:,0],f[:,1]],np.r_[f[:,1],f[:,2]])),shape=(len(v),)*2),False);k=l==np.bincount(l).argmax();m=np.cumsum(k)-1;v,f=v[k],m[f[k[f[:,0]]]]
    z=(p1-p0)/np.linalg.norm(p1-p0);lg=np.linalg.norm(p1-p0);b=c-p0;b=b-np.outer(b@z,z);y=b.sum(0)*vz;y/=np.linalg.norm(y);X=np.cross(y,z)
    p=v-p0;p=np.stack([p@X*U/1000/dk,p@y*U/1000/dk,p@z/lg*lang],1)
    if len(f)>dr:p,f=fs.simplify(p.astype(np.float32),f.astype(np.int32),1-dr/len(f))
    M=trimesh.Trimesh(p*[dk,dk,lg*U/1000/lang],f,process=False);N=np.array(M.vertex_normals)*[dk,dk,lg*U/1000/lang];N/=np.linalg.norm(N,axis=1,keepdims=True)+1e-9
    if M.volume<0:f=f[:,::-1];N=-N
    print(n,'Länge %.0f µm = %.3f'%(lg,lg*U/1000),len(p),len(f),p.min(0).round(2),p.max(0).round(2))
    np.savez_compressed('%s/%s.npz'%(Z,n),v=p.astype(np.float32),n=(N*32000).astype(np.int16),f=f.astype(np.int32),lang=lg*U/1000)
    np.savez(S+'/pr_%s.npz'%n,v=p*[dk,dk,lg*U/1000/lang]*10000,f=f)
