// Reproducible 2 x 2 conifer spray atlas. Each bough grows from the left edge
// of its cell. Needle coverage, twig colour and snow are generated together.
import { deflateSync } from 'node:zlib'
import { writeFileSync, mkdirSync } from 'node:fs'
import { fileURLToPath } from 'node:url'

const size = 2048, pitch = size / 2
const pixels = Buffer.alloc(size * size * 4)
let seed = 9170236
function rnd() {
  seed = (Math.imul(1664525,seed)+1013904223)>>>0
  return seed / 4294967296
}
function between(a,b) { return a+(b-a)*rnd() }
const point = (x,y,angle,d) => [x+Math.cos(angle)*d,y+Math.sin(angle)*d]
function segment(a,b,radius,rgb,light,taper=.3) {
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
const bark=[88,62,37]
let left,top
for(let winter=0;winter<2;winter++)for(let variant=0;variant<2;variant++){
  left=variant*pitch;top=winter*pitch
  const stem=t=>[left+16+t*952,top+506+14*Math.sin(5*t)+7*Math.sin(13*t)]
  const bud=variant?[97,124,65]:[80,122,89]
  const deep=variant?[42,65,33]:[37,70,47]
  const clumps=[]
  for(let i=1;i<=70;i++)segment(stem((i-1)/70),stem(i/70),11-i*.125,bark,between(.8,1.1),.98)
  function twig(a,theta,length,shade,exposed) {
    const end=point(...a,theta,length)
    segment(a,end,between(1.7,2.8),bark,shade)
    const n=Math.floor(length*.52)
    const colour=rnd()<.21?bud:deep
    for(let k=0;k<n;k++){
      const t=rnd(), pos=point(...a,theta,length*t)
      const len=between(12,31)*(1-.54*t*t)
      const dir=theta+(k%2===0?-1:1)*between(.26,1.32)*(1.15-.47*t)
      segment(pos,point(...pos,dir,len),between(1.1,2.6),t>.78?bud:colour,shade*between(.68,1.52))
    }
    if(winter && exposed && rnd()<.51)clumps.push([a,theta,length,shade])
  }
  const count=variant?22:17
  for(let i=0;i<count*2;i++){
    const t=(i+between(.5,1.1))/(count*2)
    const side=i%2===0?1:-1
    const root=stem(t)
    const span=Math.min(376*(1.18-.96*t), (1.01-t)*1040)*between(.52,1.1)
    const theta=side*(1.36-.56*t+between(-.15,.15))
    const shade=between(.79,1.28)*(.86+t*.31)
    const pos=f=>point(...root,theta-.28*f*side,span*f)
    for(let j=1;j<=18;j++)segment(pos((j-1)/18),pos(j/18),4-j*.16,bark,shade,.9)
    for(let j=0;j<19;j++){
      const f=(j+rnd())/19, dir=theta-side*.44*f+(j%2===0?-1:1)*between(.42,1.06)
      twig(pos(f),dir,Math.min(103,span*.27+11)*between(.57,1.2)*(1-f*.46),shade*(.77+.47*f),j%3!==1)
    }
    twig(pos(.88),theta-side*.57,span*.22,shade,true)
  }
  for(let i=0;i<72;i++){
    const t=(i+1)/74
    twig(stem(t),(i%2===0?-1:1)*between(.3,1.18),between(52,107)*(1-.51*t),between(.8,1.3),i%2)
  }
  for(const [a,theta,length,shade] of clumps){
    const value=between(.85,1.11)*Math.min(1,shade)
    for(let j=0;j<12;j++){
      const p=point(...a,theta+between(-.4,.4),rnd()*length*.77)
      segment(p,point(...p,theta+between(-.5,.5),between(6,28)),between(3,10),[193,213,226],value*between(.87,1.16),.64)
    }
  }
}
// Extend only colour into transparent texels so mip filtering preserves twig edges.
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
writeFileSync(folder+'T_ConiferSprays.png',Buffer.concat([
  Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',header),chunk('IDAT',deflateSync(rows)),chunk('IEND',Buffer.alloc(0))
]))
console.log('Grew four 1024px branches including two snow loads')
