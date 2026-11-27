import {addFieldDetails} from './field-layout.js';
// Coordinates are metres. Each ring links six outer yards and three cross-country routes.
export const OPEN_RADIUS = 900;
export const LAND_EDGE = 1000;
export const DISTRICTS = {
  cinder: {level:'CinderBasin', summit:14, angle:12, main:'Headframe', flora:'Scrub',
    sites:[['Split Mesa',-605,-380],['Signal Wash',-60,-720],['East Quarry',544,-420],['Kiln Nine',672,206],['Switchback Mine',120,666],['Dry Wells',-600,423],['Saddle Works',-45,-35]]},
  relay: {level:'WhiteoutRelay', summit:21, angle:95, main:'Dish', flora:'Spruce',
    sites:[['West Repeater',-698,-132],['Polar Array',-320,-643],['Beacon Ridge',370,-568],['Weather Station',690,122],['Northwatch',293,640],['Fir Pass',-425,558],['Relay Control',50,85]]},
  port: {level:'TidebreakPort', summit:2, angle:0, main:'Gantry', flora:'Container',
    sites:[['West Berth',-606,-445],['Bulk Terminal',-15,-706],['South Crane',561,-441],['East Quay',655,285],['Customs Yard',-35,690],['Dry Dock',-640,352],['Freight Exchange',45,-35]]},
  caldera: {level:'EmberCaldera', summit:19, angle:53, main:'CoolingStack', flora:'Basalt',
    sites:[['Ash Foundry',-670,-215],['Cinder Works',-279,-688],['Flare Station',453,-510],['Obsidian Mill',704,114],['Steamfield',268,657],['Rift Crossing',-480,522],['Core Exchange',-55,51]]}
};
const mix=(a,b,t)=>a+(b-a)*t;
function rng(seed){return ()=>{seed=(Math.imul(seed,1664525)+1013904223)>>>0;return seed/4294967296;};}
export function routeDistance(routes,x,z){
  let best=Infinity;
  for(const [[a,b],[c,d]] of routes){
    const dx=c-a,dz=d-b,t=Math.max(0,Math.min(1,((x-a)*dx+(z-b)*dz)/(dx*dx+dz*dz)));
    best=Math.min(best,(x-a-t*dx)**2+(z-b-t*dz)**2);
  }
  return Math.sqrt(best);
}
export function createDistrict(map){
  const cfg=DISTRICTS[map.id], points=cfg.sites.map(([,x,z])=>[x,z]);
  const routes=[], props=[], depots=[], obstacles=[], random=rng(map.seed);
  const sizes={Headframe:7,Dish:5,Gantry:12,CoolingStack:6,Workshop:9,Container:6,Tank:5,Barrier:2.4,Spruce:1.5,Basalt:3,Scrub:0,Chevron:0};
  function place(type,x,z,yaw=0,size=1,blocking=true){
    props.push({type,x,z,yaw,size});
    if(blocking && sizes[type]) obstacles.push({x,z,r:sizes[type]*size});
  }
  for(let i=0;i<6;i++){
    const a=points[i],b=points[(i+1)%6];
    const bend=[(a[0]+b[0])*.54,(a[1]+b[1])*.54];
    routes.push([a,bend],[bend,b]);
    if(i%2===0 || map.id==='port') routes.push([a,points[6]]);
  }
  points.forEach(([x,z],i)=>{
    const yaw=(cfg.angle+((map.id==='port')?0:i*43))*Math.PI/180,c=Math.cos(yaw),s=Math.sin(yaw);
    const local=(u,v)=>[x+c*u-s*v,z+s*u+c*v];
    place(cfg.main,...local(24,27),yaw,1+(i%3)*.12);
    place('Workshop',...local(-29,-21),yaw);
    place('Tank',...local(-40,16),yaw,1.1);
    for(let n=0;n<(map.id==='port'?9:4);n++) place('Container',...local(28+(n%3)*15,-22-Math.floor(n/3)*8),yaw);
    if(map.id==='relay') place('Dish',...local(-54,-28),yaw+2,.68);
    if(map.id==='caldera') place('CoolingStack',...local(44,32),yaw,.78);
    for(const sign of [-1,1]) place('Barrier',...local(sign*12,10),yaw);
    depots.push(local(0,5),local(-5,-6));
  });
  // The shoulders carry waystations and chevrons. The centre of every road stays open.
  for(const [a,b] of routes){
    const dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz),nx=-dz/len,nz=dx/len;
    const yaw=Math.atan2(dz,dx);
    for(let d=67;d<len-60;d+=87){
      const x=a[0]+dx*d/len,z=a[1]+dz*d/len;
      for(const side of [-1,1])place('Chevron',x+side*nx*12,z+side*nz*12,yaw,.85,false);
    }
    const x=mix(a[0],b[0],.54),z=mix(a[1],b[1],.54);
    place('Container',x+nx*24,z+nz*24,yaw);
    place('Tank',x+nx*36,z+nz*36,yaw,.74);
    depots.push([x+nx*16,z+nz*16]);
  }
  for(let i=0;i<180;i++){
    const x=(random()-.5)*1850,z=(random()-.5)*1850;
    if(routeDistance(routes,x,z)<25 || points.some(([a,b])=>Math.hypot(x-a,z-b)<85))continue;
    const k=map.id==='port'?1:3;
    for(let j=0;j<k;j++) place(cfg.flora,x+random()*13,z+random()*13,random()*6.28,.7+random()*.8);
  }
  addFieldDetails(map,cfg,routes,points,random,routeDistance,props,obstacles);
  return {routes,props,depots,obstacles,sites:cfg.sites,level:cfg.level};
}
export function districtHeight(id,x,z){
  const c=DISTRICTS[id],a=c.angle*Math.PI/180,u=x*Math.cos(a)+z*Math.sin(a),v=z*Math.cos(a)-x*Math.sin(a);
  return c.summit*(.66*Math.sin(u*.0048)*Math.cos(v*.0054)+.27*Math.sin(v*.011+u*.003)+.07*Math.cos(u*.023-v*.016));
}
