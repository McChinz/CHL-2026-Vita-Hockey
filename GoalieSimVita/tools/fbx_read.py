import struct, zlib, numpy as np, sys
def parse(path):
    d=open(path,'rb').read(); ver=struct.unpack('<I',d[23:27])[0]; big=ver>=7500
    def node(o):
        if big: end,np_,pl=struct.unpack('<QQQ',d[o:o+24]); o+=24
        else: end,np_,pl=struct.unpack('<III',d[o:o+12]); o+=12
        if end==0: return None,o
        nl=d[o]; name=d[o+1:o+1+nl].decode('latin1'); o+=1+nl
        props=[]
        for _ in range(np_):
            t=chr(d[o]); o+=1
            if t=='Y': props.append(struct.unpack('<h',d[o:o+2])[0]); o+=2
            elif t=='C': props.append(d[o]!=0); o+=1
            elif t=='I': props.append(struct.unpack('<i',d[o:o+4])[0]); o+=4
            elif t=='F': props.append(struct.unpack('<f',d[o:o+4])[0]); o+=4
            elif t=='D': props.append(struct.unpack('<d',d[o:o+8])[0]); o+=8
            elif t=='L': props.append(struct.unpack('<q',d[o:o+8])[0]); o+=8
            elif t in 'SR':
                n=struct.unpack('<I',d[o:o+4])[0]; o+=4; b=d[o:o+n]; o+=n
                props.append(b.decode('latin1') if t=='S' else b)
            elif t in 'fdlib':
                n,enc,cl=struct.unpack('<III',d[o:o+12]); o+=12; b=d[o:o+cl]; o+=cl
                if enc: b=zlib.decompress(b)
                dt={'f':'<f4','d':'<f8','l':'<i8','i':'<i4','b':'u1'}[t]
                props.append(np.frombuffer(b,dt))
            else: raise ValueError(t)
        kids=[]
        while o<end:
            k,o=node(o)
            if k is None: break
            kids.append(k)
        return (name,props,kids),end
    o=27; out=[]
    while o<len(d)-200:
        n,o=node(o)
        if n is None: break
        out.append(n)
    return out
def find(n,name): return [k for k in n[2] if k[0]==name]
