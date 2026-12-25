# Wege durch das Skelett zwischen zwei Punkten (viertel Voxel z,y,x); gibt Punkte in µm (x,y,z)
import numpy as np
from scipy.spatial import cKDTree
from scipy.sparse.csgraph import dijkstra
class Wege:
    def __init__(s,S):
        d=np.load(S+'/skel.npz');s.p=d['p'].astype(float);s.r=d['r'];s.t=cKDTree(s.p);s.g=s.t.sparse_distance_matrix(s.t,4.5).tocsr();s.g.data=s.g.data**1.6
    def weg(s,a,b):
        i,j=s.t.query(a)[1],s.t.query(b)[1];d,v=dijkstra(s.g,indices=i,return_predecessors=True);w=[j]
        while w[-1]!=i:
            w.append(v[w[-1]])
            assert w[-1]>=0,(a,b,s.p[i],s.p[j])
        w=w[::-1];return (s.p[w][:,::-1]*4+2)*2.44,s.r[w]*4*2.44,s.p[i],s.p[j]
