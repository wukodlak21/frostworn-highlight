# Builds Data/patch-V.MPQ: puts a flat marker quad (our FW_RING.blp texture) on the effect path of a hidden spell.
# Needs YOUR OWN client files (no Blizzard data is included here):
#   FW_DBC   = folder with SpellVisualEffectName/SpellVisualKit/SpellVisual/Spell .dbc extracted from your client
#   m2/      = HarmUndeadAura_Base.m2.* and HarmUndeadAura_Base00.skin.* extracted from your client's MPQs
#   libstorm.so.9 (StormLib) must be loadable. Run from this folder: FW_DBC=/path/to/dbc python3 build_mpq.py
import os
DBC = os.environ.get("FW_DBC", "dbc")
import struct,glob,ctypes as C
def load(n):
    b=open(DBC+"/"+n,"rb").read(); _,rc,fc,rs,ss=struct.unpack("<4s4I",b[:20]); s=b[20+rc*rs:]
    return {r[0]:r for r in (struct.unpack_from("<%dI"%(rs//4),b,20+i*rs) for i in range(rc))},lambda o:s[o:s.index(b"\0",o)].decode("latin1")
en,es=load("SpellVisualEffectName.dbc"); kits,_=load("SpellVisualKit.dbc"); vis,_=load("SpellVisual.dbc"); sp,_=load("Spell.dbc")
def path(spell): return es(en[kits[vis[sp[spell][131]][4]][5]][2])
m0=open(glob.glob('m2/HarmUndeadAura_Base.m2.*')[-1],'rb').read(); s0=open(glob.glob('m2/HarmUndeadAura_Base00.skin.*')[-1],'rb').read()
a=lambda d,o:struct.unpack_from("<2I",d,o)
def make(tex,geo,still,H=1.25):
    b=bytearray(m0); sk=bytearray(s0)
    if tex:
        nt,ot=a(b,0x50); name=b"SPELLS\\FW_RING.BLP\0"
        for i in range(nt):
            t,fl,ln,off=struct.unpack_from("<4I",b,ot+i*16)
            b[off:off+ln]=name+bytes(ln-len(name)); struct.pack_into("<I",b,ot+i*16+8,len(name))
    if geo:
        ni,oi=a(sk,12)   # svi trouglovi van nasheg kvadrata -> jedna tacka (nema linije)
        for k in range(ni):
            if not 6<=k<12: struct.pack_into("<H",sk,oi+k*2,0)
        quad={4:(-H,-H,0,0),5:(H,-H,1,0),6:(-H,H,0,1),7:(H,H,1,1)}
        nv,ov=a(b,0x3C)
        for i in range(nv):
            p=ov+i*48
            if i in quad:
                x,y,u,v=quad[i]; struct.pack_into("<3f",b,p,x,y,0.16); struct.pack_into("<2f",b,p+32,u,v)
            else: struct.pack_into("<3f",b,p,0,0,0)
    if still:
        nb,ob=a(b,0x2C)
        for i in range(nb):
            for k in range(3): struct.pack_into("<IIII",b,ob+i*88+16+k*20+4,0,0,0,0)
        n,o=a(b,0x98)
        for i in range(n): struct.pack_into("<h",b,o+i*2,-1)
        n,o=a(b,0x58)   # providnost: stalno puna
        for i in range(n):
            t=struct.unpack_from("<2hIIII",b,o+i*20)
            for k in range(t[4]):
                cnt,p=struct.unpack_from("<2I",b,t[5]+k*8)
                for j in range(cnt): struct.pack_into("<h",b,p+j*2,32767)
        nu,ou=a(sk,36)  # bez animirane boje
        for i in range(nu): struct.pack_into("<h",sk,ou+i*24+8,-1)
    return bytes(b),bytes(sk)
S=C.CDLL("libstorm.so.9"); H_=C.c_void_p
S.SFileCreateArchive.argtypes=[C.c_char_p,C.c_uint,C.c_uint,C.POINTER(H_)]
S.SFileAddFileEx.argtypes=[H_,C.c_char_p,C.c_char_p,C.c_uint,C.c_uint,C.c_uint]
S.SFileCloseArchive.argtypes=[H_]
h=H_(); assert S.SFileCreateArchive(b"patch-V.MPQ",0x00100000,64,C.byref(h))
def add(data,arc):
    open("tmp.bin","wb").write(data); assert S.SFileAddFileEx(h,b"tmp.bin",arc.encode(),0x200,0x02,0x02),arc
for spell,H in [(62398,1.6)]:
    p=path(spell).rsplit(".",1)[0]; m,sk_=make(1,1,1,H); add(m,p+".m2"); add(sk_,p+"00.skin"); print(spell,p,H)
add(open("FW_RING.blp","rb").read(),"Spells\\FW_RING.blp")
S.SFileCloseArchive(h)
