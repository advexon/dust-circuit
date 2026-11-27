import * as T from 'three';
import Generatormesh from '../assets/field/Generator.mesh';
import Generatorcolor from '../assets/field/Generator-color.webp';
import Generatornormal from '../assets/field/Generator-normal.webp';
import Generatororm from '../assets/field/Generator-orm.webp';
import FreightBoxmesh from '../assets/field/FreightBox.mesh';
import FreightBoxcolor from '../assets/field/FreightBox-color.webp';
import FreightBoxnormal from '../assets/field/FreightBox-normal.webp';
import FreightBoxorm from '../assets/field/FreightBox-orm.webp';
import Jerseymesh from '../assets/field/Jersey.mesh';
import Jerseycolor from '../assets/field/Jersey-color.webp';
import Jerseynormal from '../assets/field/Jersey-normal.webp';
import Jerseyorm from '../assets/field/Jersey-orm.webp';
import Drummesh from '../assets/field/Drum.mesh';
import Drumcolor from '../assets/field/Drum-color.webp';
import Drumnormal from '../assets/field/Drum-normal.webp';
import Drumorm from '../assets/field/Drum-orm.webp';
import Snagmesh from '../assets/field/Snag.mesh';
import Snagcolor from '../assets/field/Snag-color.webp';
import Snagnormal from '../assets/field/Snag-normal.webp';
import Snagorm from '../assets/field/Snag-orm.webp';
import Outcropmesh from '../assets/field/Outcrop.mesh';
import Outcropcolor from '../assets/field/Outcrop-color.webp';
import Outcropnormal from '../assets/field/Outcrop-normal.webp';
import Outcroporm from '../assets/field/Outcrop-orm.webp';
import Screemesh from '../assets/field/Scree.mesh';
import Screecolor from '../assets/field/Scree-color.webp';
import Screenormal from '../assets/field/Scree-normal.webp';
import Screeorm from '../assets/field/Scree-orm.webp';
import Brushmesh from '../assets/field/Brush.mesh';
import Brushcolor from '../assets/field/Brush-color.webp';
import Brushnormal from '../assets/field/Brush-normal.webp';
import Brushorm from '../assets/field/Brush-orm.webp';
import GasBottlemesh from '../assets/field/GasBottle.mesh';
import GasBottlecolor from '../assets/field/GasBottle-color.webp';
import GasBottlenormal from '../assets/field/GasBottle-normal.webp';
import GasBottleorm from '../assets/field/GasBottle-orm.webp';
import FuelCanmesh from '../assets/field/FuelCan.mesh';
import FuelCancolor from '../assets/field/FuelCan-color.webp';
import FuelCannormal from '../assets/field/FuelCan-normal.webp';
import FuelCanorm from '../assets/field/FuelCan-orm.webp';

const records={
  Generator:[Generatormesh,Generatorcolor,Generatornormal,Generatororm],
  FreightBox:[FreightBoxmesh,FreightBoxcolor,FreightBoxnormal,FreightBoxorm],
  Jersey:[Jerseymesh,Jerseycolor,Jerseynormal,Jerseyorm],
  Drum:[Drummesh,Drumcolor,Drumnormal,Drumorm],
  Snag:[Snagmesh,Snagcolor,Snagnormal,Snagorm],
  Outcrop:[Outcropmesh,Outcropcolor,Outcropnormal,Outcroporm],
  Scree:[Screemesh,Screecolor,Screenormal,Screeorm],
  Brush:[Brushmesh,Brushcolor,Brushnormal,Brushorm],
  GasBottle:[GasBottlemesh,GasBottlecolor,GasBottlenormal,GasBottleorm],
  FuelCan:[FuelCanmesh,FuelCancolor,FuelCannormal,FuelCanorm],
};
const cache=new Map();
function model(name){
  if(cache.has(name))return cache.get(name);
  const [bytes,...images]=records[name];
  const [nv,ni]=new Uint32Array(bytes.buffer,bytes.byteOffset,2);
  const data=new T.InterleavedBuffer(new Float32Array(bytes.buffer,bytes.byteOffset+8,nv*8),8);
  const geometry=new T.BufferGeometry();
  for(const [key,channels,offset] of [['position',3,0],['normal',3,3],['uv',2,6]])
    geometry.setAttribute(key,new T.InterleavedBufferAttribute(data,channels,offset));
  geometry.setIndex(new T.BufferAttribute(new Uint32Array(bytes.buffer,bytes.byteOffset+8+nv*32,ni),1));
  const textures=[],promises=[];
  for(const [i,url] of images.entries()){
    let accept,fail;
    promises.push(new Promise((resolve,reject)=>{accept=resolve;fail=reject;}));
    const t=new T.TextureLoader().load(url,accept,undefined,fail);
    t.colorSpace=i===0?T.SRGBColorSpace:T.NoColorSpace;
    t.flipY=false;t.anisotropy=4;t.wrapS=t.wrapT=T.RepeatWrapping;textures.push(t);
  }
  const [map,normalMap,orm]=textures;
  const material=new T.MeshStandardMaterial({map,normalMap,roughnessMap:orm,metalnessMap:orm,
    metalness:1,roughness:1,alphaTest:name==='Brush'?.36:0,side:name==='Brush'?T.DoubleSide:T.FrontSide});
  const result={material,geometry,ready:Promise.all(promises)};
  cache.set(name,result);return result;
}
export function dressField(scene,map,height){
  const groups=new Map(),wait=new Set(),transform=new T.Object3D();
  for(const p of map.district.props){
    if(!(p.type in records))continue;
    const cell=p.type+'/'+Math.floor(p.x/125)+'/'+Math.floor(p.z/125);
    if(!groups.has(cell))groups.set(cell,[]);
    groups.get(cell).push(p);
  }
  for(const group of groups.values()){
    const name=group[0].type,{material,geometry,ready}=model(name);
    const mesh=new T.InstancedMesh(geometry,material,group.length);
    const sink={Outcrop:.87,Scree:.15,Snag:.16,Brush:.08}[name]??0;
    const center=group.reduce((v,p)=>v.add(new T.Vector3(p.x,0,p.z)),new T.Vector3()).divideScalar(group.length);
    group.forEach((p,i)=>{
      transform.position.set(p.x-center.x,height(map,p.x,p.z)-sink*p.size,p.z-center.z);
      transform.rotation.y=-p.yaw;transform.scale.setScalar(p.size);transform.updateMatrix();
      mesh.setMatrixAt(i,transform.matrix);
    });
    mesh.computeBoundingSphere();mesh.receiveShadow=true;
    mesh.castShadow=name!=='FuelCan' && name!=='Brush';
    const range={Outcrop:700,Snag:400,Scree:220,Brush:160,FuelCan:80,GasBottle:110}[name]??200;
    const lod=new T.LOD();lod.position.copy(center);
    lod.addLevel(mesh,0);lod.addLevel(new T.Object3D(),range+mesh.boundingSphere.radius);
    scene.add(lod);wait.add(ready);
  }
  return Promise.all(wait);
}
