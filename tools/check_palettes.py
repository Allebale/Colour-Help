# How far apart the palettes' colours are for each kind of colour blindness (CIE Lab distance after
# Machado et al. 2009, full strength): the game's colours (now) and this mod's (new). Needs numpy.
import numpy as np, itertools
M={'protan':[[0.152286,1.052583,-0.204868],[0.114503,0.786281,0.099216],[-0.003882,-0.048116,1.051998]],
'deutan':[[0.367322,0.860646,-0.227968],[0.280085,0.672501,0.047413],[-0.011820,0.042940,0.968881]],
'tritan':[[1.255528,-0.076749,-0.178779],[-0.078411,0.930809,0.147602],[0.004733,0.691367,0.303900]]}
def lin(c): c=np.array(c)/255.; return np.where(c<=.04045,c/12.92,((c+.055)/1.055)**2.4)
def lab(l):
    l=np.clip(l,0,1); X=np.array([[.4124,.3576,.1805],[.2126,.7152,.0722],[.0193,.1192,.9505]])@l/np.array([.9505,1,1.089])
    f=np.where(X>.008856,np.cbrt(X),7.787*X+16/116); return np.array([116*f[1]-16,500*(f[0]-f[1]),200*(f[1]-f[2])])
def h(s): return [int(s[i:i+2],16) for i in (0,2,4)]
def sim(s,m): return lab(np.array(M[m])@lin(h(s)))
def d(a,b,m): return np.linalg.norm(sim(a,m)-sim(b,m))
now=dict(yellow='F5C020',red='C03030',blue='4040C0',goop='5A3A20',fire='E06010',elec='D8C820')
new={'protan':dict(yellow='F5C020',red='FFFFFF',blue='1E50FF',goop='5A3A20',fire='FFE000',elec='48B8FF'),
'deutan':dict(yellow='F5C020',red='FFFFFF',blue='1E50FF',goop='5A3A20',fire='FFE000',elec='48B8FF'),
'tritan':dict(yellow='F5C020',red='E01818',blue='003C46',goop='5A3A20',fire='FF2020',elec='70F0FF')}
for m in M:
  for nm,p in (('now',now),('new',new[m])):
    for g in (('yellow','red','blue'),('goop','fire','elec')):
      print(m,nm,[(a,b,round(d(p[a],p[b],m))) for a,b in itertools.combinations(g,2)])
