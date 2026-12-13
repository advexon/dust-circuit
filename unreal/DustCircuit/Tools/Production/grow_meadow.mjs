import { deflateSync } from 'node:zlib'
import { writeFileSync, mkdirSync } from 'node:fs'
import { fileURLToPath } from 'node:url'

const size = 2048, pitch = size / 4
const pixels = Buffer.alloc(size * size * 4)
let seed = 4987521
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
// Green meadow, dry bunchgrass, winter rushes and heather. Each row has
// 2 leafy tufts, one seed-bearing tuft and one flowering tuft.
const biomes=[
  [[128,147,62],[90,122,57],[173,161,85],[213,195,133]],
  [[166,129,74],[150,137,77],[190,150,81],[228,195,132]],
  [[133,139,122],[146,142,120],[174,157,114],[206,215,226]],
  [[126,124,63],[76,104,60],[145,102,61],[199,150,171]]
]
let left,top
for(let habitat=0;habitat<4;habitat++) for(let type=0;type<4;type++) {
  left=pitch*type;top=pitch*habitat
  const palette=biomes[habitat]
  const tuftCount=type===2?4:6
  for(let j=0;j<tuftCount;j++){
    const base=left+65+(j+between(-.2,.2))*380/(tuftCount-1)
    const vigor=between(.6,1.1)*(j===0||j===tuftCount-1?.72:1)
    const direction=between(-28,33)
    for(let i=0;i<38;i++){
      const tipped=type>=2&&i%11===0
      const start=base+between(-32,32)
      const spread=(tipped?43:108)*between(-1,1)
      const lean=direction+spread
      const curl=between(-13,15)
      const width=tipped?1.65:between(1.6,4.6)
      const height=Math.min(455,(tipped?between(320,435):between(125,type>=2?258:377))*vigor)
      const sag=between(.55,1.55)*Math.abs(spread)
      const stem=t=>[start+lean*t**1.53+curl*4*t*(1-t),top+509-height*t+sag*t*t*t]
      const shade=between(.72,1.21)
      const color=palette[rnd()<(type===2?.45:.13)?2:(i+type)%2]
      for(let k=0;k<10;k++){
        const t=k*.1
        const w=s=>width*(tipped?.93:.13+.75*Math.sqrt(1-s)+.34*Math.sin(Math.PI*s))
        const a=stem(t),b=stem(t+.1)
        segment(a,b,w(t),color,shade*(.46+.73*t),w(t+.1)/w(t))
        if(k<9&&!tipped)segment([a[0]+.35,a[1]],[b[0]+.35,b[1]],.55,color,shade*(.81+.57*t),1)
        if(habitat===2 && k>5 && i%3===0)
          segment(a,b,w(t)*.75,[227,234,245],shade*.89,.95)
        if((habitat===3||type===3)&&k>2&&k<9&&i%3===0){
          const side=k%2?-1:1
          const c=point(...a,side*.89-1.57,between(10,18))
          segment(a,c,3.6,color,shade*(.8+.38*t),.2)
        }
      }
      if(!tipped)continue
      const tip=stem(1)
      if(type===2||habitat===1||habitat===2){
        const angle=-1.57+lean*.005
        for(let n=0;n<16;n++){
          const p=point(...tip,angle,n*2.45)
          segment(p,point(...p,angle+(n%2?1:-1)*between(.3,.87),between(9,18)*(1-.48*n/16)),2.2,palette[3],shade,.21)
        }
      }else if(habitat===0){
        const petal=rnd()<.42?[255,211,80]:[251,242,217]
        for(let n=0;n<9;n++){
          const a=n/9*6.283
          segment(tip,[tip[0]+11*Math.cos(a),tip[1]+7*Math.sin(a)],2.5,petal,shade,.97)
        }
        segment(tip,[tip[0],tip[1]-2],4,[245,161,24],1,.86)
      }else{
        for(let n=0;n<15;n++){
          const x=tip[0]+between(-6,6)*(1-.83*n/15),y=tip[1]-n*2.45
          segment([x,y],[x+between(-4,4),y-4],3.7,[194,125,170],between(.78,1.28),.54)
        }
      }
    }
  }
}
// Extend only colour into transparent texels so mip filtering preserves blade edges.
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
writeFileSync(folder+'T_MeadowTufts.png',Buffer.concat([
  Buffer.from([137,80,78,71,13,10,26,10]),chunk('IHDR',header),chunk('IDAT',deflateSync(rows)),chunk('IEND',Buffer.alloc(0))
]))
console.log('Grew 16 seasonal grass and wildflower clusters')
