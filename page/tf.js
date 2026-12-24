'use strict';
// ---- disk side: a ProDOS volume in a .2mg / .po / .woz image, the game's LZ packing ----
function woz(buf){                       // the bits of a 3.5-inch disk (WOZ 2) -> its 1600 blocks; .bad: the ones without a good reading
  const b=new Uint8Array(buf),v=new DataView(buf),at={},img=new Uint8Array(819200),bad=new Set(),six=new Int16Array(256).fill(-1);
  '96979A9B9D9E9FA6A7ABACADAEAFB2B3B4B5B6B7B9BABBBCBDBEBFCBCDCECFD3D6D7D9DADBDCDDDEDFE5E6E7E9EAEBECEDEEEFF2F3F4F5F6F7F9FAFBFCFDFEFF'.match(/../g).forEach((h,i)=>six[parseInt(h,16)]=i);       // the disk bytes that stand for 0-63
  for(let o=12;o+8<=b.length;){const n=String.fromCharCode(b[o],b[o+1],b[o+2],b[o+3]);at[n]=o+8;o+=8+v.getUint32(o+4,true);}
  if(b[3]!==0x32||b[at.INFO+1]!==2)throw new Error('not a 3.5-inch WOZ 2 image');
  const sector=(q,p,to)=>{const c=[0,0,0],out=new Uint8Array(524);let n=0;                 // 524 bytes in groups of 3, three running sums
    const g=k=>{const h=six[q[p]],r=[h<<2&192|six[q[p+1]],h<<4&192|six[q[p+2]],h<<6&192|six[q[p+3]]];p+=k+1;return r;};
    for(let i=0;i<703;i++)if(six[q[p+i]]<0||p+i>=q.length)return false;
    for(;;){const l=n===522,r=g(l?2:3);c[0]=(c[0]&255)*2;if(c[0]&256)c[0]++;
      for(const [i,from,to] of [[0,0,2],[1,2,1],[2,1,0]]){if(i===2&&l)break;const x=r[i]^c[from]&255;c[to]+=x;if(c[from]>255){c[to]++;c[from]&=255;}out[n++]=x;}
      if(l)break;}
    const s=g(3);if(s[0]!==(c[2]&255)||s[1]!==(c[1]&255)||s[2]!==(c[0]&255))return false;img.set(out.subarray(12),to);return true;};
  for(let t=0,base=0;t<80;t++)for(let side=0,ns=12-(t>>4);side<2;side++,base+=ns){for(let i=0;i<ns;i++)bad.add(base+i);
    const k=b[at.TMAP+2*t+side];if(k===255)continue;const e=at.TRKS+8*k,s=v.getUint16(e,true)*512,n=v.getUint32(e+4,true),q=[];
    for(let i=0,x=0;i<n+9000;i++){const j=i%n;x=x<<1|b[s+(j>>3)]>>7-(j&7)&1;if(x&128){q.push(x);x=0;}}
    for(let a=0;a+8<q.length;a++){if(q[a]!==0xD5||q[a+1]!==0xAA||q[a+2]!==0x96)continue;const h=q.slice(a+3,a+8).map(x=>six[x]);
      if(h.some(x=>x<0)||h[0]^h[1]^h[2]^h[3]^h[4]||h[0]!==(t&63)||(h[2]&1)!==t>>6||(h[2]>>5&1)!==side||h[1]>=ns||!bad.has(base+h[1]))continue;
      for(let p=a+8;p<a+60;p++)if(q[p]===0xD5&&q[p+1]===0xAA){if(q[p+2]===0xAD&&sector(q,p+4,512*(base+h[1])))bad.delete(base+h[1]);if(q[p+2]===0xAD||q[p+2]===0x96)break;}}}
  img.bad=bad;return img;}
function image(buf){const v=new DataView(buf);let o=0;if(v.getUint32(0)>>>8===0x574F5A)return woz(buf);if(v.getUint32(0)===0x32494D47)o=v.getUint32(24,true);return new Uint8Array(buf,o);}
function volume(d){                       // every file of the volume: path -> bytes
  const blk=n=>d.subarray(n*512,n*512+512),u16=(b,o)=>b[o]|b[o+1]<<8,out={};
  const file=(st,key,eof)=>{const r=new Uint8Array(eof);let lost=false;const gone=n=>{if(d.bad&&n&&d.bad.has(n))lost=true;},put=(i,n)=>{gone(n);if(n&&i*512<eof)r.set(blk(n).subarray(0,Math.min(512,eof-i*512)),i*512);};
    const ix=(base,n)=>{if(!n)return;gone(n);const b=blk(n);for(let k=0;k<256;k++)put(base+k,b[k]|b[k+256]<<8);};
    if(st===1)put(0,key);else if(st===2)ix(0,key);else{gone(key);const m=blk(key);for(let k=0;k<128;k++)ix(k*256,m[k]|m[k+256]<<8);}return lost?null:r;};
  const dir=(n,path)=>{let first=true;while(n){const b=blk(n);for(let e=0;e<13;e++){if(first&&e===0)continue;const o=4+e*39,st=b[o]>>4,l=b[o]&15;if(!st)continue;
      const nm=String.fromCharCode(...b.subarray(o+1,o+1+l)),key=u16(b,o+17),eof=b[o+21]|b[o+22]<<8|b[o+23]<<16;
      if(st===13)dir(key,path+nm+'/');else if(st<4){const f=file(st,key,eof);if(f)out[path+nm]=f;}}first=false;n=u16(b,2);}};
  dir(2,'');return out;}
// damaged and stray bytes of the known copy: [byte, was, now]; done only where every one of them is as expected
const REPAIR={'C2.OB.LZ':[[186,10,2],[192,8,0]],'C1.SB.LZ':[[22382,14,6],[22388,12,4]]};                                  // before unpacking
const CLEAN={'L2.SB.LZ':[[23012,0x3D,0xDD],[23020,0x3D,0xDD],[23028,0x3D,0xDD],[30524,0x3D,0xDD],[30532,0x3D,0xDD],[30540,0x3D,0xDD]],'C1.SB.LZ':[[47423,0xED,0xDD]]};   // after
function mend(d,l){if(!l||!l.every(f=>d[f[0]]===f[1]))return d;d=d.slice();l.forEach(f=>d[f[0]]=f[2]);return d;}
function unlz(d,name){const was=d;d=mend(d,REPAIR[name]);const fixed=d!==was;
  const n=(d[0]|d[1]<<8|d[2]<<16|d[3]<<24)>>>0;if(n>1<<20)throw new Error(name+' is not packed as expected');const out=new Uint8Array(n),ring=new Uint8Array(256),t=new Uint8Array(256);let p=4,o=0,r=0;
  for(let i=0;i<128&&o<n;i++){ring[128+i]=d[p];out[o++]=d[p++];}
  while(o<n){if(p>=d.length)throw new Error(name+' ends too early');const c=d[p++];if(!c){const v=d[p++];out[o++]=v;ring[r]=v;r=r+1&255;}
    else{const f=d[p++];for(let i=0;i<c;i++)t[i]=ring[f+i&255];for(let i=0;i<c;i++){if(o<n)out[o++]=t[i];ring[r]=t[i];r=r+1&255;}}}
  const res=mend(out,CLEAN[name]);res.fixed=fixed;return res;}                                 // .fixed: damage was repaired
function files(bufs){const all={};for(const b of bufs){const v=volume(image(b));for(const k in v){const nm=k.split('/').pop();all[nm]=nm.endsWith('.LZ')?all[nm]||null:v[k];if(nm.endsWith('.LZ')&&!all[nm.slice(0,-3)])all[nm.slice(0,-3)]=unlz(v[k],nm);}}return all;}
if(typeof module!=='undefined')module.exports={image,volume,unlz,files};
