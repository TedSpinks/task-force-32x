#!/usr/bin/env python3
"""m68klink32: a small linker for the 68000 half of a 32X ROM. The image starts at --base (0x8803F0, behind the 32X header in ROM),
the .text.keepboot section (Sega's start-up block and the jump table, m68k/start.s) first; .vectors and .header are dropped;
no .data / .bss allowed. Only the gptr* objects (small pointer tables) sit between the code halves. Data sections that would end past the 512 KB window ($900000) are given addresses in the
1 MB bank window instead ($900000 + ROM offset, bank 0; start.s sets $A15104 = 0), so the image can grow to about 1 MB.
Banked location data (--bank0 ROMOFF --banked OBJ --banks-out FILE): the sections of OBJ named .rodata.<kind><location>
(one per array: compile it with -fdata-sections) are taken out of the image and packed by location into 1 MB ROM banks from ROM offset
ROMOFF on, each location's arrays inside one bank, with addresses in the $900000 window; the bytes from ROMOFF on go to FILE, and the bank
of each location is written into the image's symbol loc_bank (u8 per location); loc_load selects it ($A15104) before reading any. The first object's functions are ordered so that their 16-bit PC-relative references reach the pointer tables.
Output: the bytes from base on.
Usage: m68klink32.py -o md.bin [-m map.txt] [options] obj1.o obj2.o ...   (the map lists global symbols and every placed .text/.rodata section)"""
import sys,struct,re
RAM=0xFF0000
BANK=0x100000      # the 68000's 1 MB bank window at $900000 shows ROM bank n ($A15104 = n)
WIN_END=0x900000   # end of the 68000's 512 KB ROM window at $880000
R_32,R_16,R_8,R_PC32,R_PC16,R_PC8,R_PLT32,R_PLT16,R_PLT8=1,2,3,4,5,6,13,14,15
class Sec:
    def __init__(s,obj,idx,name,typ,flags,off,size,link,info,align,data):
        s.obj,s.idx,s.name,s.type,s.flags,s.size,s.align,s.data=obj,idx,name,typ,flags,size,align or 1,data; s.link,s.info=link,info; s.addr=None
class Obj:
    def __init__(s,path):
        d=open(path,'rb').read(); s.path=path; s.d=d
        assert d[:4]==b'\x7fELF' and d[4]==1 and d[5]==2, "need ELF32 big-endian: "+path
        (e_type,e_machine,_,_,_,shoff,_,_,_,_,shentsize,shnum,shstrndx)=struct.unpack('>HHIIIIIHHHHHH',d[16:52])
        assert e_machine==4,"not m68k"
        raw=[]
        for i in range(shnum):
            raw.append(struct.unpack('>IIIIIIIIII',d[shoff+i*shentsize:shoff+(i+1)*shentsize]))
        stab=raw[shstrndx]; strs=d[stab[4]:stab[4]+stab[5]]
        def nm(o): return strs[o:strs.index(b'\0',o)].decode()
        s.secs=[]
        for i,(n,t,f,a,o,sz,l,inf,al,es) in enumerate(raw):
            data=b'' if t in(0,8) else d[o:o+sz]
            s.secs.append(Sec(s,i,nm(n),t,f,o,sz,l,inf,al,data))
        s.syms=[]; s.relas=[]
        for sec in s.secs:
            if sec.type==2:
                strt=s.secs[sec.link].data
                for k in range(len(sec.data)//16):
                    n,v,sz,info,oth,shn=struct.unpack('>IIIBBH',sec.data[k*16:k*16+16])
                    name=strt[n:strt.index(b'\0',n)].decode() if n else ''
                    s.syms.append((name,v,sz,info>>4,info&15,shn))
            if sec.type==4: s.relas.append(sec)
def link(objs,out,mapf,pad,base,bank0=None,banked=None,banks_out=None):
    secs=[x for o in objs for x in o.secs if (x.flags&2) and x.type in(1,8,14,15,16,17) and x.name not in ('.vectors','.header')]  # SHF_ALLOC
    groups={}; locbank={}; bimg=bytearray()
    if banked:
        bo=[o for o in objs if o.path.split('/')[-1]==banked][0]
        for x in bo.secs:
            m=re.match(r'\.rodata\.[a-z]+?(\d+)$', x.name)
            if m and x in secs: groups.setdefault(int(m.group(1)),[]).append(x)
        r=bank0
        for loc in sorted(groups):
            size=sum((x.size+3)&~3 for x in groups[loc])
            assert size<=BANK, 'location %d data over 1 MB'%loc
            if r//BANK != (r+size-1)//BANK: r=(r//BANK+1)*BANK
            locbank[loc]=r//BANK
            for x in groups[loc]:
                r=(r+3)&~3; x.addr=0x900000+(r%BANK); x.rom=r; r+=x.size
        bkend=r
    rom=[]; ram_data=[]; bss=[]
    def al(v,a): return (v+a-1)//a*a
    pc=base
    for x in secs:
        if x.name=='.text.keepboot': assert pc==base, 'one start-up section'; x.addr=pc; x.load=pc; pc+=x.size
    def is_rom(x): return x.addr is None and x.type==1 and not x.flags&1 and not x.name.startswith('.data') and not hasattr(x,'rom')
    first=[o for o in objs if o.path.split('/')[-1].startswith('main')][0]
    ftext=[x for x in first.secs if x in secs and is_rom(x) and x.name.startswith('.text')]
    mid=[x for x in first.secs if x in secs and is_rom(x) and x.name.startswith('.rodata')]
    for o in objs[1:]:
        if o.path.split('/')[-1].startswith('gptr'): mid+=[x for x in o.secs if x in secs and is_rom(x)]
    # functions with PC16 references (to .rodata / pointer tables in 'mid') go next to mid, the others at the outer ends,
    # so that the PC16 references stay within +-32 KB even when the first object's code is larger than 64 KB
    pcref={}                                          # section index -> offsets of its PC16 references
    for rs in first.relas:
        for k in range(len(rs.data)//12):
            ro,ri=struct.unpack('>II',rs.data[k*12:k*12+8])
            if ri&255 in (R_PC16,R_PLT16): pcref.setdefault(rs.info,[]).append(ro)
    refs=[x for x in ftext if x.idx in pcref]; others=[x for x in ftext if x.idx not in pcref]
    def halves(lst):
        tot=sum(x.size for x in lst); acc=0; a=[]
        for x in lst:
            if acc*2>=tot: break
            a.append(x); acc+=x.size
        return a,[x for x in lst if x not in a]
    oa,ob=halves(others)
    # every PC16 reference must reach the pointer tables in mid (+-32 KB). Candidate placements of the referencing functions around
    # mid are measured exactly (each reference to the far end of mid) and the first that fits is used.
    msz=sum(x.size+4 for x in mid)
    def fits(left,right):
        d=0                                       # left: listed outermost first
        tot=sum(x.size+2 for x in left)
        pos=0
        for x in left:
            for o in pcref[x.idx]:
                if tot-pos-o+msz>32766: return False
            pos+=x.size+2
        pos=0
        for x in right:                           # right: innermost first
            for o in pcref[x.idx]:
                if pos+o+msz>32766: return False
            pos+=x.size+2
        return True
    def split_alt(lst):                           # largest nearest mid, alternating sides, the side with less code first
        l=[];r=[];sl=0;sr=0
        for x in sorted(lst,key=lambda x:-x.size):
            if sl<=sr: l.append(x); sl+=x.size
            else: r.append(x); sr+=x.size
        return l[::-1],r
    def split_off(lst):                           # by reference offsets (the first ones far into the function go outside)
        tot=sum(x.size for x in lst); lhs=[]; rhs=[]
        for x in sorted(lst,key=lambda x:-min(pcref[x.idx])):
            if sum(y.size for y in lhs)*2<tot: lhs.append(x)
            else: rhs.append(x)
        return lhs,sorted(rhs,key=lambda x:(x.size-max(pcref[x.idx])))
    def split_alt2(lst):                          # as split_alt, each side then ordered by its references
        l,r=split_alt(lst)
        return sorted(l,key=lambda x:-min(pcref[x.idx])),sorted(r,key=lambda x:(x.size-max(pcref[x.idx])))
    for f in (split_alt2,split_alt,split_off):
        ra,rb=f(refs)
        if fits(ra,rb): break
    order=oa+ra+mid+rb+ob
    import os
    if os.environ.get('LINKDBG'): print('refs',sum(x.size for x in refs),'mid',sum(x.size for x in mid),'others',sum(x.size for x in others), sorted(((x.size,x.name) for x in mid),reverse=True)[:6])
    done=set(id(x) for x in order)
    rest=[x for x in secs if id(x) not in done and is_rom(x)]
    order+=[x for x in rest if x.name.startswith('.text')]+[x for x in rest if not x.name.startswith('.text')]   # code first: data may go past the window
    for x in order:
        if is_rom(x):
            pc=al(pc,max(x.align,2)); x.load=pc; x.addr=pc
            if pc+x.size>WIN_END:              # past the 512 KB window at $880000: data only, read through the bank window
                assert not x.name.startswith('.text'), 'code past the 512 KB window: '+x.name
                x.addr=pc+0x80000              # $900000 + ROM offset (bank register $A15104 = 0)
            pc+=x.size
    rom_end=pc
    if banked: assert rom_end<=WIN_END, 'with banked location data the rest of the image must fit the 512 KB window (bank 0 is not always selected)'
    assert not any(x.size and x.addr is None and (x.type==8 or x.name.startswith(('.data','.bss'))) for x in secs), 'no .data/.bss in a ROM-only image'
    ram=RAM; dstart=ram
    for x in secs:
        if x.addr is None and x.type==1 and x.name.startswith('.data'):
            ram=al(ram,max(x.align,2)); x.addr=ram; ram+=x.size
    dend=ram; bstart=ram
    for x in secs:
        if x.addr is None and (x.type==8 or x.name.startswith('.bss')):
            ram=al(ram,max(x.align,2)); x.addr=ram; ram+=x.size
    bend=ram
    # remaining writable progbits (e.g. .data.*) handled above; anything unplaced:
    for x in secs:
        if x.addr is None: raise SystemExit("unplaced section %s in %s"%(x.name,x.obj.path))
    # data init image placed after rom code
    dinit=al(rom_end,4); datasecs=[x for x in secs if x.type==1 and x.addr>=RAM]
    init_img=b''
    for x in sorted(datasecs,key=lambda s:s.addr):
        gap=x.addr-dstart-len(init_img); init_img+=b'\0'*gap+x.data
    rom_size=dinit+len(init_img)-base
    img=bytearray(rom_size)
    # symbols
    gsyms={'__data_load':dinit,'__data_start':dstart,'__data_end':dstart+len(init_img),'__bss_start':bstart,'__bss_end':bend,'__ram_end':bend}
    for o in objs:
        for (name,v,sz,bind,typ,shn) in o.syms:
            if shn==0 or not name or typ==4: continue
            if shn!=0xFFF1 and shn<0xFF00 and o.secs[shn].addr is None: continue   # dropped sections (.vectors, .header)
            if bind in (1,2):
                a=v if shn==0xFFF1 else o.secs[shn].addr+v
                if name in gsyms and bind==1 and gsyms[name]!=a and name in [n for (n,*_) in o.syms]: pass
                gsyms[name]=a
    for o in objs:
        for rs in o.relas:
            tgt=o.secs[rs.info]
            if tgt.addr is None or not(tgt.flags&2): continue
            buf=bytearray(tgt.data)
            for k in range(len(rs.data)//12):
                off,info,add=struct.unpack('>IIi',rs.data[k*12:k*12+12]); si,ty=info>>8,info&255
                name,v,sz,bind,typ,shn=o.syms[si]
                if shn==0xFFF1: S=v
                elif shn==0:
                    if name not in gsyms: raise SystemExit("undefined symbol: "+name)
                    S=gsyms[name]
                else: S=o.secs[shn].addr+v
                P=tgt.addr+off
                if ty==R_32: buf[off:off+4]=struct.pack('>I',(S+add)&0xFFFFFFFF)
                elif ty==R_16: buf[off:off+2]=struct.pack('>H',(S+add)&0xFFFF)
                elif ty==R_8: buf[off:off+1]=bytes([(S+add)&0xFF])
                elif ty==R_PLT32 and off>=2 and buf[off-2:off] in (b'\x4e\xb9',b'\x4e\xf9'):
                    buf[off:off+4]=struct.pack('>I',(S+add)&0xFFFFFFFF)   # LLVM quirk: jsr/jmp abs.l tagged PLT32 => absolute
                elif ty in(R_PC32,R_PLT32): buf[off:off+4]=struct.pack('>i',S+add-P)
                elif ty in(R_PC16,R_PLT16):
                    r=S+add-P
                    if not -32768<=r<32768: raise SystemExit("PC16 out of range at %s+%x (%s) in %s"%(tgt.name,off,name,getattr(o,"path",o)))
                    buf[off:off+2]=struct.pack('>h',r)
                elif ty in(R_PC8,R_PLT8):
                    r=S+add-P
                    if not -128<=r<128: raise SystemExit("PC8 out of range")
                    buf[off:off+1]=struct.pack('>b',r)
                else: raise SystemExit("unsupported reloc type %d (%s)"%(ty,name))
            tgt.data=bytes(buf)
    for x in secs:
        if x.type==1 and x.addr<RAM and not hasattr(x,'rom'): img[x.load-base:x.load-base+x.size]=x.data
    if banked:
        assert base-0x880000+len(img) <= bank0, ('68000 image runs into the banked data', hex(base-0x880000+len(img)), hex(bank0))
        bimg=bytearray(bkend-bank0)
        for loc in groups:
            for x in groups[loc]: bimg[x.rom-bank0:x.rom-bank0+x.size]=x.data
        a=gsyms['loc_bank']-base
        for loc,b in locbank.items(): img[a+loc]=b
        open(banks_out,'wb').write(bimg)
        print('banked location data: %d locations, ROM %x-%x, banks %s'%(len(groups),bank0,bkend,[locbank[k] for k in sorted(locbank)]))
    assert not init_img
    if pad and len(img)%pad: img+=b'\0'*(pad-len(img)%pad)
    open(out,'wb').write(img)
    if mapf:
        with open(mapf,'w') as m:
            ent=[(v,k) for k,v in gsyms.items()]
            for o in objs:                        # every placed section too (static functions have no global symbol)
                for x in o.secs:
                    if getattr(x,'addr',None) is not None and x.size and (x.name.startswith('.text') or x.name.startswith('.rodata')):
                        ent.append((x.addr,'[%s %s %d]'%(x.name,o.path.split('/')[-1],x.size)))
            for v,k in sorted(ent): m.write("%08x %s\n"%(v,k))
    print("linked %d bytes, rom code end %x, data init %d bytes, ram %x-%x"%(len(img),rom_end,len(init_img),RAM,bend))
if __name__=="__main__":
    a=sys.argv[1:]; out='rom.bin'; mapf=None; pad=0; files=[]; base=0x8803F0; bank0=None; banked=None; banks_out=None
    i=0
    while i<len(a):
        if a[i]=='-o': out=a[i+1]; i+=2
        elif a[i]=='-m': mapf=a[i+1]; i+=2
        elif a[i]=='--pad': pad=int(a[i+1],0); i+=2
        elif a[i]=='--base': base=int(a[i+1],0); i+=2
        elif a[i]=='--bank0': bank0=int(a[i+1],0); i+=2
        elif a[i]=='--banked': banked=a[i+1]; i+=2
        elif a[i]=='--banks-out': banks_out=a[i+1]; i+=2
        else: files.append(a[i]); i+=1
    link([Obj(f) for f in files],out,mapf,pad,base,bank0,banked,banks_out)
