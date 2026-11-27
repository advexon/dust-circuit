import {fieldRadii} from './field-layout.js';
import * as T from 'three';
import {mergeGeometries} from 'three/addons/utils/BufferGeometryUtils.js';

const dark='#313d40',steel='#737e7b',white='#d6d2b8',rust='#a44f33',yellow='#e2a54b',glass='#334f57';
const meshCache=new Map();
const point=(x,y,z)=>new T.Vector3(x,y,z);
export function districtMesh(type){
  if(meshCache.has(type))return meshCache.get(type);
  const pieces=[];
  function part(geo,color,x,y,z,rotation=null){
    if(rotation)geo.applyQuaternion(rotation);
    geo.translate(x,y,z);
    const rgb=new T.Color(color),count=geo.attributes.position.count;
    geo.setAttribute('color',new T.Float32BufferAttribute(Array.from({length:count},()=>[rgb.r,rgb.g,rgb.b]).flat(),3));
    pieces.push(geo.toNonIndexed());
    geo.dispose();
  }
  const box=(x,y,z,w,h,d,c)=>part(new T.BoxGeometry(w,h,d),c,x,y,z);
  const cone=(x,y,z,top,bottom,h,c,n=14)=>part(new T.CylinderGeometry(top,bottom,h,n),c,x,y,z);
  function bar(a,b,r,c,n=6){
    const start=point(...a),end=point(...b),v=end.clone().sub(start),mid=start.addScaledVector(v,.5);
    part(new T.CylinderGeometry(r,r,v.length(),n),c,mid.x,mid.y,mid.z,
      new T.Quaternion().setFromUnitVectors(point(0,1,0),v.normalize()));
  }
  function tower(w,h,c){
    for(const x of [-1,1])for(const z of [-1,1]){
      const at=t=>[x*w*(1-.55*t),t*h,z*w*(1-.55*t)];
      bar(at(0),at(1),.25,c);box(x*w,.14,z*w,1.2,.42,1.2,dark);
      for(let j=0;j<4;j++){
        const a=at(j/4),b=at((j+1)/4);
        if(x===1)bar(a,[-b[0],b[1],b[2]],.12,c);
        if(z===1)bar(a,[b[0],b[1],-b[2]],.12,c);
      }
    }
    box(0,h,0,w*1.5,.55,w*1.5,steel);
  }
  if(type==='Container'){
    box(0,1.32,0,11.9,2.72,2.52,'#80523f');
    for(const z of [-1.29,1.29]){
      for(let x=-5.5;x<=5.5;x+=.53)box(x,1.32,z,.14,2.42,.10,'#ab7053');
      for(const y of [.13,2.58])box(0,y,z,12.04,.17,.15,steel);
    }
    for(const x of [-6,6])for(const z of [-.95,-.29,.29,.95])bar([x,.28,z],[x,2.42,z],.06,white);
  }else if(type==='Workshop'){
    box(0,2.1,0,14.2,4.5,8.4,'#788079');box(0,4.43,0,15.2,.38,9.4,'#434d51');
    for(const z of [-4.24,4.24]){
      box(-2,.99,z,2,2,.16,dark);
      for(const x of [1,3.2,5.4])box(x,2.5,z,1.65,1.25,.15,glass);
      box(0,3.86,z,14.3,.33,.16,yellow);
    }
    for(const x of [-7.18,7.18]){box(x,1.78,0,.18,3.6,5.2,dark);for(let j=0;j<6;j++)box(x*1.014,.5+j*.53,0,.08,.38,5,steel);}
    cone(-5.4,5.5,2.8,.27,.32,2.2,rust);box(3,4.95,-1,2.7,.85,1.8,steel);
  }else if(type==='Tank'){
    cone(0,4.4,0,4.4,4.4,9,'#85918a',28);cone(0,9.5,0,.32,4.58,1.2,white,28);
    for(const y of [.3,3,6.9,8.9])cone(0,y,0,4.49,4.49,.18,dark,28);
    for(const x of [-.31,.31])bar([x,0,4.5],[x,9.7,4.5],.055,yellow);
    for(let h=.35;h<9.7;h+=.44)bar([-.31,h,4.5],[.31,h,4.5],.045,yellow);
  }else if(type==='Headframe'){
    tower(4.6,19,rust);box(0,20,0,5.8,2.1,5.2,dark);
    for(const x of [-2,2]){bar([x,20,0],[x+8,3,0],.33,steel);bar([x,21,0],[x-9,2,0],.085,dark);}
    box(0,21.4,0,6.6,.55,5.8,yellow);cone(0,23,0,.12,.17,3.1,white);
  }else if(type==='Dish'){
    tower(3.6,12,steel);
    // A tilted, shallow parabolic reflector with a rim and three feed supports.
    const tilt=new T.Quaternion().setFromAxisAngle(point(0,0,1),.58);
    const at=(x,y,z)=>point(x,y,z).applyQuaternion(tilt).add(point(0,13.8,0)).toArray();
    const profile=[new T.Vector2(.06,0),new T.Vector2(2,.15),new T.Vector2(4,.62),new T.Vector2(6,1.37),new T.Vector2(7.4,2.1),new T.Vector2(7.4,1.92),new T.Vector2(4,.42),new T.Vector2(.06,-.24)];
    part(new T.LatheGeometry(profile,36),white,0,13.8,0,tilt);
    for(const a of [0,2.1,4.2])bar(at(7*Math.cos(a),2,7*Math.sin(a)),at(0,5,0),.10,steel);
    const cap=at(0,5,0);cone(...cap,.32,.45,1,rust);
  }else if(type==='Gantry'){
    for(const x of [-7,7])for(const z of [-6,6]){
      bar([x,0,z],[x*.8,22,z*.83],.65,rust);bar([x,4,z],[-x*.8,19,z*.83],.23,yellow);
      box(x,.55,z,3,1.4,2,dark);
    }
    for(const z of [-4.7,4.7]){
      box(6,22,z,43,1,1.1,rust);bar([-11,22,z],[-8,30,z],.38,yellow);
      bar([-8,30,z],[25,22,z],.32,yellow);bar([20,22,z],[20,12,z],.07,dark);
    }
    box(20,12,0,3.6,1.1,10,yellow);box(-5,24,0,5,3.5,6,white);box(-2.4,24,0,.15,2.2,5.6,glass);
  }else if(type==='CoolingStack'){
    cone(0,8,0,4.2,6.4,17,'#696d6a',24);cone(0,19,0,4.9,4.2,5.3,'#7c807e',24);
    cone(0,21.8,0,5,5,.45,rust,24);cone(0,22.04,0,4.45,4.45,.07,dark,24);
    cone(7.3,7,2,1.1,1.5,14,rust);for(const y of [9,12])cone(7.3,y,2,1.28,1.28,.8,white);
  }else if(type==='Coaster'){
    // A shallow-draught container feeder, with tapered bow, bridge wings and deck cargo.
    const stations=[[-64,3],[-58,9],[-43,11],[35,11],[50,9],[64,.55]];
    const positions=[],indices=[];
    for(const [x,w] of stations)positions.push(x,1,-w*.72,x,6,-w,x,8.3,-w,x,8.3,w,x,6,w,x,1,w*.72);
    for(let i=0;i<stations.length-1;i++)for(let j=0;j<6;j++){
      const a=i*6+j,b=i*6+(j+1)%6;indices.push(a,b,a+6,b,b+6,a+6);
    }
    for(const [i,reverse] of [[0,false],[5,true]])for(let j=1;j<5;j++){
      const a=i*6;indices.push(a,a+(reverse?j+1:j),a+(reverse?j:j+1));
    }
    const hull=new T.BufferGeometry();hull.setAttribute('position',new T.Float32BufferAttribute(positions,3));
    hull.setAttribute('uv',new T.Float32BufferAttribute(positions.flatMap((_,i)=>i%3===0?[positions[i]*.05,positions[i+1]*.1]:[]),2));
    hull.setIndex(indices);hull.computeVertexNormals();part(hull,'#3e4b54',0,0,0);
    box(-42,11.4,0,11,6.4,16,white);box(-42,16.3,0,14,3.7,18,white);box(-41.8,17,0,14.3,1.17,18.35,glass);
    box(-42,18.6,0,15,.6,19.1,white);cone(-49,15,4.6,1.4,1.85,8.4,rust);cone(-49,19.7,4.6,1.48,1.48,1.25,dark);
    for(let i=0;i<6;i++)for(let j=0;j<5;j++)for(let k=0;k<(i+j)%3+1;k++)
      box(-26+i*12.4,9.7+k*2.7,-5.6+j*2.8,12,2.58,2.56,[rust,'#526966',steel,'#77744e'][((i+2*j+k)%4)]);
    for(const x of [-55,49])bar([x,8,0],[x,23,0],.16,steel);
  }else if(type==='Conveyor'){
    // Paired Warren trusses carry an inclined belt from the stone hopper to the sorting shed.
    for(const side of [-1,1]){
      const z=side*1.14;
      bar([-8,1.35,z],[8,6.2,z],.13,steel);bar([-8,2.45,z],[8,7.3,z],.12,rust);
      for(let j=0;j<8;j++){
        const x=-8+j*2,y=1.35+j*.607;
        bar([x,y+(j%2?1.1:0),z],[x+2,y+.607+(j%2?0:1.1),z],.095,yellow);
      }
      for(const x of [-6,1,7]){const h=1.35+(x+8)*.303;bar([x,0,z*1.25],[x,h,z],.16,steel);box(x,.12,z*1.25,.7,.3,.7,dark);}
    }
    for(let j=0;j<22;j++){const x=-8+j*.75;box(x,1.55+(x+8)*.303,0,.81,.26,2.1,dark);}
    cone(-7.6,2.55,0,2.1,.76,1.95,rust,8);box(7.9,6.8,0,2.4,1.7,2.85,yellow);
  }else if(type==='WeatherHut'){
    for(const x of [-3,3])for(const z of [-2,2])box(x,.4,z,.45,.8,.45,dark);
    box(0,1.92,0,7.2,2.95,4.6,'#994838');
    for(const side of [-1,1]){
      const verts=[-3.85,3.3,side*2.65, 3.85,3.3,side*2.65, 3.85,4.65,0, -3.85,4.65,0];
      const g=new T.BufferGeometry();g.setAttribute('position',new T.Float32BufferAttribute(verts,3));
      g.setAttribute('uv',new T.Float32BufferAttribute([0,0,1,0,1,1,0,1],2));
      g.setIndex(side>0?[0,1,2,0,2,3]:[2,1,0,3,2,0]);g.computeVertexNormals();part(g,'#e2e7df',0,0,0);
      box(0,2.15,side*2.33,1.7,1.15,.10,white);box(0,2.15,side*2.4,1.48,.94,.09,glass);
    }
    box(-3.63,1.5,0,.1,2.05,.94,'#464e48');bar([2,2,0],[2,8,0],.07,steel);
    for(let j=0;j<3;j++){const a=j*2.094;bar([2,7.76,0],[2+Math.cos(a)*.7,7.76,Math.sin(a)*.7],.035,dark);cone(2+Math.cos(a)*.7,7.77,Math.sin(a)*.7,.18,.11,.24,dark,10);}
  }else if(type==='Forklift'){
    box(-.25,.79,0,2.55,.89,1.49,yellow);box(-1.29,1.03,0,.77,.91,1.55,'#c2812c');
    for(const x of [-1.03,.8])for(const z of [-.73,.73]){
      const r=x>0?.48:.37;bar([x,r,z-.18],[x,r,z+.18],r,dark,18);
      bar([x,r,z-.185],[x,r,z+.185],r*.52,steel,16);
    }
    box(-.22,1.47,0,.62,.18,.61,dark);box(-.52,1.7,0,.14,.61,.61,dark);
    for(const x of [-.82,.53])for(const z of [-.58,.58])bar([x,1.05,z],[x,2.35,z],.066,dark);
    box(-.13,2.39,0,1.7,.13,1.4,yellow);
    for(const z of [-.49,.49]){box(1.28,1.84,z,.14,3.56,.14,steel);box(1.41,.67,z,.13,1.15,.14,dark);box(1.98,.15,z,1.25,.105,.14,steel);}
    box(1.29,2.98,0,.16,.21,1.13,steel);box(1.36,.91,0,.16,.28,1.16,dark);
  }else if(type==='PipeWorks'){
    for(const x of [-4,0,4]){box(x,.28,0,1.05,.6,4.7,'#8c8983');for(const z of [-1.5,1.5])box(x,1.08,z,.35,1.7,.45,steel);}
    for(const [j,z] of [-1.4,0,1.4].entries()){
      const h=1.88+j*.33,r=.31+j*.065,c=j===1?'#c39859':'#92644e';
      bar([-4.6,h,z],[4.55,h,z],r,c,20);
      for(const x of [-3.7,-.4,3.8])bar([x-.08,h,z],[x+.08,h,z],r*1.32,steel,20);
      bar([-4.55,h,z],[-4.55,.4,z],r,c,20);
      bar([1.1,h,z],[1.1,h+.79,z],.12,steel);
      const wheel=new T.TorusGeometry(.36,.055,8,24);part(wheel,'#ac4431',1.1,h+.83,z,new T.Quaternion().setFromAxisAngle(point(1,0,0),Math.PI/2));
    }
  }else if(type==='Spruce'){
    cone(0,2.5,0,.33,.58,5,'#53453a',8);
    for(let j=0;j<4;j++){cone(0,3+j*2.25,0,.12,3.3-j*.64,4.3-j*.38,'#354e49',11);cone(0,4.1+j*2.25,0,.06,1.78-j*.35,2.22-j*.2,'#c7dadc',11);}
  }else if(type==='Basalt'){
    for(const [x,z,r,h] of [[0,0,2.2,9],[-2.6,1.1,1.35,5.3],[2,1.9,1.15,6.2],[.8,-2.7,1.5,4]]){
      cone(x,h/2-.12,z,r*.87,r,h,'#504d52',6);cone(x,h-.15,z,r*.64,r*.87,.45,'#75665d',6);
    }
  }else if(type==='Scrub'){
    for(let j=0;j<6;j++){const a=j*2.4;bar([0,-.1,0],[Math.cos(a)*1.2,.8+j%2*.45,Math.sin(a)*1.2],.085,'#86714e');}
  }else if(type==='Chevron'){
    box(0,.74,0,.14,1.6,.14,dark);box(0,1.64,0,.27,.48,.25,yellow);
  }else if(type==='Barrier'){
    box(0,.5,0,4.2,1.15,1.1,'#a8aaa1');for(const x of [-1.5,0,1.5])box(x,1.08,0,.45,.14,1.14,yellow);
  }
  const geometry=mergeGeometries(pieces);pieces.forEach(g=>g.dispose());meshCache.set(type,geometry);return geometry;
}
export function dressDistrict(scene,map,height,weathered){
  const mat=new T.MeshStandardMaterial({vertexColors:true,roughness:.78,metalness:.17});
  const hardware=new Set(['Conveyor','WeatherHut','PipeWorks','Forklift','Gantry','Workshop','Tank','Headframe','Container','CoolingStack','Dish']);
  const transform=new T.Object3D();
  for(const type of new Set(map.district.props.map(p=>p.type))){
    if(type in fieldRadii)continue;
    const props=map.district.props.filter(p=>p.type===type);
    const batch=new T.InstancedMesh(districtMesh(type),hardware.has(type)?weathered:mat,props.length);
    props.forEach((p,i)=>{
      transform.position.set(p.x,height(map,p.x,p.z),p.z);transform.rotation.y=-p.yaw;
      transform.scale.setScalar(p.size);transform.updateMatrix();batch.setMatrixAt(i,transform.matrix);
    });
    batch.castShadow=batch.receiveShadow=true;scene.add(batch);
  }
}
