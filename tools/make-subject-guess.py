#!/usr/bin/env python3
"""make-subject-guess.py — trains data/models/subject-guess.bin

used_by: nobody at run time, see data/models/README.md
rules:   needs only numpy and Pillow. The order of the numbers in feats() is the
         same as in make_input() of app/core/gimpsubjectguess.c

make-subject-guess.py FOLDER OUTPUT

FOLDER has for each photo NAME.jpg
  NAME.jpg.feat     what gimp_object_finder_get_features() gives, 256x64x64 floats
  NAME.jpg.ref.png  the subject, white on black, by BEN2 (MIT License)
A photo whose reference is wrong teaches the wrong thing: take it out.
"""
import numpy as np,glob,sys,os
from PIL import Image
rng=np.random.default_rng(1)
fs=[f for f in sorted(glob.glob(sys.argv[1]+'/*.jpg')) if os.path.exists(f+'.ref.png') and os.path.exists(f+'.feat')]
X=[];Y=[]
for f in fs:
    x=np.fromfile(f+'.feat',np.float32).reshape(256,64,64)
    y=np.asarray(Image.open(f+'.ref.png').convert('L').resize((64,64),4)).astype(np.float32)/255
    X.append(x);Y.append(y)
X=np.stack(X);Y=np.stack(Y); print(len(fs),'photos',Y.mean())
def pool(x,k):   # mean around each cell
    n=x.shape[-1];c=np.pad(np.cumsum(np.cumsum(x,-1,dtype=np.float64),-2),[(0,0)]*(x.ndim-2)+[(1,0),(1,0)]); a=np.arange(n); lo=np.maximum(a-k,0); hi=np.minimum(a+k+1,n)
    s=c[...,hi[:,None],hi[None]]-c[...,lo[:,None],hi[None]]-c[...,hi[:,None],lo[None]]+c[...,lo[:,None],lo[None]]
    return (s/((hi-lo)[:,None]*(hi-lo)[None])).astype(np.float32)
yy,xx=(np.mgrid[0:64,0:64]+.5)/32-1
P=np.stack([xx,yy,xx**2,yy**2,np.exp(-(xx**2+yy**2)*2)]).astype(np.float32)
def feats(X,M,V):   # M mean, V 256xk projection
    k=V.shape[1]; Z=np.einsum('nchw,ck->nkhw',X-M[None,:,None,None],V)
    c=np.exp(-(xx**2+yy**2)*3).astype(np.float32); c/=c.sum(); e=np.ones((64,64),np.float32); e[8:56,8:56]=0; e/=e.sum()
    ctr=(Z*c).sum((2,3)); edge=(Z*e).sum((2,3)); L=[Z,pool(Z,3)[:,:],pool(Z,9)]
    g=lambda v:np.broadcast_to(v[:,:,None,None],(len(X),v.shape[1],64,64))
    L+= [g(ctr),g(edge), ((Z-g(ctr))**2).mean(1,keepdims=True), ((Z-g(edge))**2).mean(1,keepdims=True), (Z*g(ctr)).mean(1,keepdims=True),(Z*g(edge)).mean(1,keepdims=True)]
    L.append(np.broadcast_to(P[None],(len(X),5,64,64)))
    return np.concatenate(L,1).astype(np.float32)
def iou(p,y): return np.minimum(p,y).sum()/max(np.maximum(p,y).sum(),1e-6)
class Net:
    def __init__(s,n,h=48,h2=24):
        s.W=[rng.normal(0,1/np.sqrt(a),(a,b)).astype(np.float32) for a,b in((n,h),(h,h2),(h2,1))]; s.b=[np.zeros(b,np.float32) for b in(h,h2,1)]
        s.m=[0*w for w in s.W+s.b]; s.v=[0*w for w in s.W+s.b]; s.t=0
    def fwd(s,x,drop=0):
        s.a=[x]; 
        for i in range(3):
            x=x@s.W[i]+s.b[i]
            if i<2:
                x=np.maximum(x,0)
                if drop: x=x*(rng.random(x.shape)>drop)/(1-drop)
            s.a.append(x)
        return 1/(1+np.exp(-np.clip(x[:,0],-30,30)))
    def step(s,x,y,w,lr,wd):
        p=s.fwd(x,.2); g=((p-y)*w)[:,None]/len(x); G=[];B=[]
        for i in (2,1,0):
            G.insert(0,s.a[i].T@g+wd*s.W[i]); B.insert(0,g.sum(0)); g=(g@s.W[i].T)*(s.a[i]>0) if i else None
        s.t+=1
        for j,(q,gr) in enumerate(zip(s.W+s.b,G+B)):
            s.m[j]=.9*s.m[j]+.1*gr; s.v[j]=.99*s.v[j]+.01*gr*gr; q-=lr*(s.m[j]/(1-.9**s.t))/(np.sqrt(s.v[j]/(1-.99**s.t))+1e-7)
def train(idx,K=40,it=2500,h=48,wd=3e-3,aug=True):
    A=X[idx]; M=A.mean((0,2,3)); q=(A-M[None,:,None,None]).transpose(0,2,3,1).reshape(-1,256)[::7]; w,v=np.linalg.eigh(q.T@q/len(q)); V=(v[:,-K:]/np.sqrt(w[-K:])).astype(np.float32)
    F=feats(A,M,V).transpose(0,2,3,1); T=Y[idx]; mu=F.mean((0,1,2)); sd=F.std((0,1,2))+1e-3; F=(F-mu)/sd
    if aug: # mirrored positions are nearly the same for the features
        F2=F.copy(); F2[...,-5]*=-1; F=np.concatenate([F,F2]); T=np.concatenate([T,T])
    n=Net(F.shape[-1],h); F=F.reshape(-1,F.shape[-1]); T=T.reshape(-1)
    for i in range(it):
        j=rng.integers(0,len(F),2048); n.step(F[j]+rng.normal(0,.15,(2048,F.shape[1])).astype(np.float32),T[j],1.0,2e-3*(1-i/it)+1e-4,wd)
    return M,V,mu,sd,n
def predict(m,x):
    M,V,mu,sd,n=m; F=(feats(x[None],M,V)[0].transpose(1,2,0)-mu)/sd; return n.fwd(F.reshape(-1,F.shape[-1])).reshape(64,64)

# photos where BEN2 was not sure, or saw nothing at all, teach nothing
w=np.array([np.abs(y-.5).mean()*2*(y.max()>.8)*(.01<(y>.5).mean()<.93) for y in Y]); keep=np.where(w>.8)[0]
print(len(keep),'photos are used')
K=24; H=48; m=train(keep,K,5000,H); M,V,mu,sd,n=m
v=[iou(predict(m,X[i])>.5,Y[i]>.5) for i in keep]; print('on the same photos %.3f'%np.mean(v))
out=[np.array([M.size,K,len(mu),H,24],np.float32),M,V.T,mu,sd]+[x for i in range(3) for x in (n.W[i].T,n.b[i])]
b=b'GCSG\1\0\0\0'+b''.join(np.ascontiguousarray(a,np.float32).tobytes() for a in out)
open(sys.argv[2],'wb').write(b); print(len(b),'bytes', V.shape, len(mu))
