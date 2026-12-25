# Misst, wie weit Wind und Scheibe die Pflanzen schieben (WIND_HLSL, GLAS_HLSL nachgerechnet) und vergleicht mit WEG in ae_deko.py.
# Vorher Vorschau-Szenen rechnen: dekoszene out/a 0 40 bach; dekoszene out/r 0 40 rund.  Aufruf: python3 weg.py out/a out/r
import json,os,struct,numpy as np,sys,re
AE=os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../Unreal/AntsEverywhere/');R=AE+'Rohdaten/Deko/'
info=json.load(open(R+'deko.json'))
py=open(AE+'Content/Python/ae_deko.py',encoding='utf-8').read()
ns={}
for n in ('PFLANZE','WEG'): exec(re.search('^'+n+r' = \{.*?\}$',py,re.M|re.S).group(0),ns)
PF=ns['PFLANZE']
def lade(n):
    b=open(R+n+'.glb','rb').read(); jl=struct.unpack('<I',b[12:16])[0]; j=json.loads(b[20:20+jl]); B=b[28+jl:]
    out=[]
    for pr in j['meshes'][0]['primitives']:
        def f(i):
            A=j['accessors'][i];v=j['bufferViews'][A['bufferView']];o=v.get('byteOffset',0)+A.get('byteOffset',0)
            c={'SCALAR':1,'VEC2':2,'VEC3':3,'VEC4':4}[A['type']];t={5126:np.float32,5123:np.uint16,5121:np.uint8,5125:np.uint32}[A['componentType']]
            a=np.frombuffer(B,t,A['count']*c,o).reshape(-1,c).astype(np.float32)
            return a/np.iinfo(t).max if A.get('normalized') else a
        a=pr['attributes'];p=f(a['POSITION'])[:,[0,2,1]]*100
        c=f(a['COLOR_0'])[:,:3] if 'COLOR_0' in a else np.ones_like(p)
        mn=j.get('materials',[{}]*9)[pr.get('material',0)].get('name','') if 'material' in pr else ''
        s=np.random.default_rng(1).permutation(len(p))[:6000]; ext=np.argsort(-np.linalg.norm(p[:,:2],axis=1))[:500]
        s=np.concatenate([s,ext]); out.append((mn,p[s],c[s]))
    return out
def Rr(e):
    m=.1; return np.where(e<m,m*np.exp((np.maximum(e,-.8)-m)/m),e)
def glas(q,lo,hi,r):
    if r>0:
        mid=.5*(lo+hi);d=q-mid;l=np.maximum(np.linalg.norm(d,axis=1),.001);inn=r-.02
        return mid+d*((inn-Rr(inn-l))/l)[:,None]
    lo=lo+.02;hi=hi-.02; q=lo+Rr(q-lo); return hi-Rr(hi-q)
mesh={};mx={}
for sz in sys.argv[1:]:
    d=json.load(open(sz+'/szene.json'));o=d['origin'];g=d['size'];lo=np.array([o[2],o[0]]);hi=np.array([o[2]+g[2],o[0]+g[0]]);r=d['rund']
    for q in d['inst']:
        n,k=d['meshes'][q[0]]
        if n not in info: n=n if n.startswith('SM_') else 'SM_'+n
        if n not in info: continue
        key=info[n]['textur'];z=info[n].get('textur2')
        if key not in PF and key!='polster' and not z: continue
        if n not in mesh: mesh[n]=lade(n)
        a=-q[7];c,s=np.cos(a),np.sin(a);M=np.array([[c,-s,0],[s,c,0],[0,0,1]])
        up=np.array([q[6],q[4],q[5]]);up/=np.linalg.norm(up);v=np.cross([0,0,1],up);C=up[2];K=np.array([[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]]);T=np.eye(3)+K+K@K/(1+C)
        for mn,p,col in mesh[n]:
            kk=z if (z and 'Deko2' in mn) else key
            W=(p*q[8])@(T@M).T+np.array([q[3],q[1],q[2]])
            bi,fl=(PF[kk][2],PF[kk][3]) if kk in PF else (0,.014)
            b=col[:,2] if kk in PF else 0*col[:,2]; gg=col[:,1] if kk in PF else col[:,0]**2
            H=np.array([.35,-.94])
            for sg in (0.,1.):
                weg=sg*9.76*b*bi; off=H*weg[:,None]+sg*np.array([.8,.8])*(fl*gg*1.25)[:,None]
                Q=W[:,:2]+off; G=glas(Q,lo,hi,r)-W[:,:2]; dz=weg*weg*.12+sg*.6*fl*gg*1.25
                D=np.sqrt((G**2).sum(1)+dz**2); w=mx.setdefault(kk,[0,0,0]); w[0]=max(w[0],float(D.max())); w[2]=max(w[2],float(np.sqrt((off**2).sum(1)+dz**2).max())); w[1]=max(w[1],float(np.linalg.norm(glas(W[:,:2],lo,hi,r)-W[:,:2],axis=1).max()))
for k,w in sorted(mx.items()): print(k,'gesamt %.2f  nur Glas %.2f  nur Wind %.2f'%tuple(w),' erlaubt',ns['WEG'].get(k,3.0),'' if w[0]<ns['WEG'].get(k,3.0) else ' ZU KLEIN')
