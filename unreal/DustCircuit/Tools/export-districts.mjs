import {fieldRadii} from '../../../src/field-layout.js';
import {mkdirSync,writeFileSync} from 'node:fs';
import {MAPS} from '../../../src/maps.js';
import {districtMesh} from '../../../src/district-art.js';
import {districtHeight,routeDistance} from '../../../src/districts.js';
const dest=new URL('../Saved/Authoring/districts/',import.meta.url);
mkdirSync(dest,{recursive:true});
const save=(name,value)=>writeFileSync(new URL(name+'.json',dest),JSON.stringify(value));
for(const map of MAPS){
  const data=map.district,axis=Array.from({length:241},(_,i)=>(i-120)*10),surface=[],roads=[];
  for(const z of axis)for(const x of axis){
    const rim=Math.max(0,Math.min(1,(Math.hypot(x,z)-970)/180));
    surface.push(Math.round(100*(districtHeight(map.id,x,z)+rim*rim*(map.id==='port'?1:32+18*Math.sin(x*.014)*Math.cos(z*.011)))));
    const lane=routeDistance(data.routes,x,z);
    const yard=data.sites.some(([,sx,sz])=>Math.hypot(x-sx,z-sz)<56);
    roads.push(yard?185:Math.round(255*Math.max(0,Math.min(1,(15-lane)/8))));
  }
  save(map.id,{...data,id:map.id,name:map.name,axis,surface,roads,formations:map.formations});
}
const types=new Set(MAPS.flatMap(m=>m.district.props.map(p=>p.type)));
for(const type of types){
  if(type in fieldRadii)continue;
  const g=districtMesh(type),a=g.attributes;
  const rows=Array.from({length:a.position.count},(_,i)=>[
    Math.round(a.position.getX(i)*100),Math.round(a.position.getZ(i)*100),Math.round(a.position.getY(i)*100),
    a.normal.getX(i),a.normal.getZ(i),a.normal.getY(i),a.uv.getX(i),a.uv.getY(i),
    a.color.getX(i),a.color.getY(i),a.color.getZ(i)].map(x=>Math.round(x*10000)/10000));
  if(rows.some(row=>row.some(v=>!Number.isFinite(v))))throw new Error('Invalid geometry in '+type);
  save('SM_'+type,rows);
}
