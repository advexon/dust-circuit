import { deflateSync } from 'node:zlib'
import { writeFileSync, mkdirSync } from 'node:fs'
import { fileURLToPath } from 'node:url'

const size = 2048, pitch = size / 2
const pixels = Buffer.alloc(size * size * 4)
let seed = 8307744
function rnd() {
  seed = (Math.imul(1664525,seed)+1013904223)>>>0
  return seed / 4294967296
}
function between(a,b) { return a+(b-a)*rnd() }
const point = (x,y,angle,d) => [x+Math.cos(angle)*d,y+Math.sin(angle)*d]
function segment(a,b,radius,rgb,light,taper=.3) {


  // Fold overhanging sprays inward and taper the silhouette to the stalk,
  // so no leaf is clipped by the cell boundaries in a grazing view.
  const fit=p=>{
    const height=(top+pitch-p[1])/pitch
    const ext=475*Math.min(1,Math.max(.02,height*5.9))
    const x=p[0]-(left+512)
    const t=Math.abs(x)/ext
    const width=t<.8?t:.8+.2*Math.tanh(5*(t-.8))
    return [left+512+Math.sign(x)*width*ext,p[1]]
  }
  a=fit(a)
  b=fit(b)
  const vx=b[0]-a[0], vy=b[1]-a[1], len2=vx*vx+vy*vy
  if(len2 < .1) return
  const x0=Math.max(left+4, Math.floor(Math.min(a[0],b[0])-radius-1))
  const x1=Math.min(left+pitch-5, Math.ceil(Math.max(a[0],b[0])+radius+1))
  const y0=Math.max(top+4, Math.floor(Math.min(a[1],b[1])-radius-1))
  const y1=Math.min(top+pitch-5, Math.ceil(Math.max(a[1],b[1])+radius+1))
  for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){
    const dx=x-a[0],dy=y-a[1], t=Math.min(1,Math.max(0,(dx*vx+dy*vy)/len2))
    const sx=dx-t*vx,sy=dy-t*vy
    const coverage=Math.min(1, radius*(1+t*(taper-1))+.5-Math.sqrt(sx*sx+sy*sy))
    if(coverage<=0) continue
    const i=(x+y*size)*4, m=light*(.80+t*.29)*coverage
    for(let j=0;j<3;j++)pixels[i+j]=Math.min(255,pixels[i+j]*(1-coverage)+rgb[j]*m)
    pixels[i+3]=255-(255-pixels[i+3])*(1-coverage)
  }
}
// Each cell grows from the bottom centre. Sunlit leaves show their midrib
// and short veins. Tiny paired leaflets are grouped on arid tree sprays.
let left,top
for(let species=0;species<2;species++)for(let variation=0;variation<2;variation++){
  left=variation*pitch
  top=species*pitch
  const bark=species?[97,64,36]:[117,103,68]
  const deep=species?[99,98,46]:[55,97,33]
  const newLeaf=species?(variation?[175,154,67]:[141,148,65]):variation?[142,164,47]:[110,145,55]
  const bud=(root,axis,distance,t)=>point(...root,axis+Math.sin(t*Math.PI)*.07,distance*t)
  const leaves=[]
  function stalk(root,axis,length,width,brightness,order){
    const sample=t=>bud(root,axis,length,t)
    for(let i=0;i<14;i++)
      segment(sample(i/14),sample((i+1)/14),width*(1-i/15),bark,brightness,.94)
    if(order>0){
      const count=order===1?8:12
      for(let k=0;k<count;k++){
        const t=.06+.9*(k+between(.13,.95))/count
        const tilt=(k%2?-1:1)*between(.38,1.12)*(1.1-.35*t)
        const len=length*between(.39,.71)*(1-.51*t)
        stalk(sample(t),axis+tilt,len,width*.52,brightness*between(.86,1.23),order-1)
      }
      return
    }
    const count=species?12:8
    const variant=rnd()
    for(let i=0;i<count;i++){
      const t=(i+between(.23,.99))/count
      const from=sample(t),a=axis+(i%2?-1:1)*between(.6,1.38)
      const to=point(...from,a,species?13:22)
      segment(from,to,1.1,bark,brightness,.73)
      const light=brightness*between(.72,1.17)
      const bias=Math.min(1,variant*.38+between(.08,.43)+t*.19)
      const tone=deep.map((v,i)=>(v+(newLeaf[i]-v)*bias))
      leaves.push([to,a,light,tone])
    }
  }
  const base=[left+512,top+1006]
  stalk(base,-1.57,695,10,.98,2)
  for(let v=0;v<4;v++)
    stalk(base,-1.57+(v%2?1:-1)*between(.29,.84),between(428,563),6,between(.79,.96),1)
  function leaf(origin,a,light,rgb,length,width){
    const axis=point(0,0,a,length),side=point(0,0,a+1.57,width)
    const edge=(t,h)=>[origin[0]+axis[0]*t+side[0]*h,origin[1]+axis[1]*t+side[1]*h]
    const n=Math.ceil(length*.84)
    const step=length/n*.68
    const curl=between(-.44,.44)
    for(let i=0;i<n;i++){
      const t=(i+.5)/n
      const arc=curl*Math.sin(Math.PI*t)
      const radius=(species?Math.sin(t*Math.PI)**.67:Math.sin(Math.PI*t**.66)**.67)*(1+.056*Math.sin(t*31))
      const middle=edge(t,arc)
      segment(edge(t,arc-radius),middle,step,rgb,light*(.89+.19*t),1)
      segment(middle,edge(t,arc+radius),step,rgb,light*(.78+.13*t),1)
      if(i<n-1)segment(middle,edge(t+1/n,curl*Math.sin(Math.PI*(t+1/n))),.79,rgb,light*1.3,.91)
    }
    for(let j=1;j<=4;j++){
      const t=j*.148,side=j%2?1:-1
      segment(edge(t,curl*Math.sin(Math.PI*t)),edge(t+.18,side*.6),.63,rgb,light*1.27,.62)
    }
  }
  for(const [p,a,l,rgb] of leaves){
    const shade=l*(.78+.46*(1-(p[1]-top)/pitch))
    if(!species){
      leaf(p,a,shade,rgb,between(35,76),between(11,34))
    }else{
      const len=between(49,105)
      segment(p,point(...p,a,len),1.4,bark,shade,.48)
      for(let j=0;j<9;j++){
        const at=point(...p,a,len*(j+.4)/9)
        leaf(at,a+(j%2?1:-1)*between(.65,1.22),shade*between(.77,1.39),rgb,between(16,33),between(4,9))
      }
    }
  }
}
// Extend only colour into transparent texels so mip filtering preserves leaf edges.
let live=new Uint8Array(size*size)
for(let i=0;i<live.length;i++)live[i]=pixels[i*4+3]>96?1:0
for(let pass=0;pass<12;pass++){
  const next=live.slice()
  for(let i=size+1;i<live.length-size-1;i++){
    if(live[i])continue
    const j=live[i-1]?i-1:live[i+1]?i+1:live[i-size]?i-size:live[i+size]?i+size:0
    if(!j)continue
    for(let c=0;c<3;c++)pixels[4*i+c]=pixels[4*j+c]
    next[i]=1
  }
  live=next
}
function chunk(name,data){
  const b=Buffer.alloc(data.length+12)
  b.writeUInt32BE(data.length);b.write(name,4,'ascii');data.copy(b,8)
  let crc=-1
  for(const x of b.subarray(4,b.length-4)){
    crc^=x
    for(let i=0;i<8;i++)crc=(crc>>>1)^((crc&1)*0xedb88320)
  }
  b.writeUInt32BE((~crc)>>>0,b.length-4)
  return b
}
const header=Buffer.alloc(13)
header.writeUInt32BE(size,0);header.writeUInt32BE(size,4);header[8]=8;header[9]=6
const rows=Buffer.alloc((size*4+1)*size)
for(let y=0;y<size;y++)pixels.copy(rows,1+(size*4+1)*y,4*y*size,4*(y+1)*size)
const folder=fileURLToPath(new URL('../../../../assets/forest/',import.meta.url))
mkdirSync(folder,{recursive:true})
writeFileSync(folder+'T_Broadleaf.png',Buffer.concat([
  Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',header),chunk('IDAT',deflateSync(rows)),chunk('IEND',Buffer.alloc(0))
]))
console.log('Grew leafy and dryland variations')
