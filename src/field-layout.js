// Scans are normalized to metres during authoring. Radii cover solid, drive-height geometry.
export const fieldRadii = {
  Generator:.65, FreightBox:.75, Jersey:1.55, Drum:.42, Snag:1.4, Outcrop:4.9,
  Scree:1.02, Brush:0, GasBottle:.35, FuelCan:.24,
};
export const landmarkRadii={Conveyor:9, WeatherHut:4.7, Forklift:2, PipeWorks:5.4,Coaster:0};
export function addFieldDetails(map,config,routes,points,random,roadDistance,props,obstacles){
  function set(type,x,z,yaw=0,size=1){
    props.push({type,x,z,yaw,size,detail:true});
    const r=(fieldRadii[type]??landmarkRadii[type])*size;
    if(r)obstacles.push({x,z,r});
  }
  points.forEach(([x,z],i)=>{
    const yaw=(config.angle+(map.id==='port'?0:i*43))*Math.PI/180,c=Math.cos(yaw),s=Math.sin(yaw);
    const at=(type,u,v,turn=0,size=1)=>set(type,x+u*c-v*s,z+u*s+v*c,yaw+turn,size);
    // A compressor pad, relay shelter, cargo bay and pipe manifold give each arrival a purpose.
    if(map.id==='cinder'){
      at('Conveyor',-20,20,-.24);at('Generator',-30,11,.2);at('FuelCan',-28.7,11,.7);
      at('Jersey',-36,-8,.10);at('Drum',-32,-9);at('Drum',-31,-9.4);at('FreightBox',-33,-10.3,.2);
    }else if(map.id==='relay'){
      at('WeatherHut',-27,15,.17);at('Generator',-33,11,.3);at('GasBottle',-31.6,11.4);at('FuelCan',-31.8,10.5,.1);
      at('Snag',-34,-13,.6,.77);at('Scree',-38,-10,2,.9);
    }else if(map.id==='port'){
      at('Forklift',-33,9,-.48);at('FreightBox',-30.1,8.4,.12);at('FreightBox',-30.2,9.9,-.05);
      at('Jersey',-37,-9,.05);at('Drum',-34,-10);at('Drum',-33,-10);at('Drum',-33.5,-10.8);
    }else{
      at('PipeWorks',-24,14,.05);at('Generator',-31,10,.25);at('GasBottle',-31.8,10.8);at('GasBottle',-32.5,10.9);
      at('Jersey',-37,-9,-.14);at('Drum',-32,-11);at('FuelCan',-30.8,-10.4);
    }
    // Stock is grouped beside the roller doors and in each outbound loading yard.
    for(let j=0;j<5;j++)at(j%2?'Drum':'FreightBox',-24+j*1.45,-14.2+(j%2)*1.05,random()*.35);
    for(let j=0;j<4;j++)at(j%3?'FreightBox':'GasBottle',14+j*1.5,-18.3+(j%2)*1.4,random()*.4);
    if(map.id==='port')at('Forklift',5,-27,1.7);
  });
  for(const [a,b] of routes){
    const dx=b[0]-a[0],dz=b[1]-a[1],len=Math.hypot(dx,dz),nx=-dz/len,nz=dx/len;
    const x=a[0]+dx*.54,z=a[1]+dz*.54,yaw=Math.atan2(dz,dx);
    for(const [type,along,side] of [['Jersey',-5,19],['FreightBox',4,18.8],['Drum',5.4,19.3],['FuelCan',4.5,20.2]]){
      set(type,x+dx/len*along+nx*side,z+dz/len*along+nz*side,yaw);
    }
    if(map.id!=='port'){
      for(let i=0;i<10;i++){
        const t=.16+random()*.68,side=(random()<.5?-1:1)*(14+random()*25);
        const xx=a[0]+dx*t+nx*side,zz=a[1]+dz*t+nz*side;
        if(roadDistance(routes,xx,zz)>13 && points.every(([u,v])=>Math.hypot(xx-u,zz-v)>67))
          set(map.id==='caldera' || i%3===0?'Scree':'Brush',xx,zz,random()*6.28,.58+random()*.88);
      }
    }
  }
  if(map.id==='port'){
    set('Coaster',-435,-1110,.035,1);set('Coaster',515,-1136,3.09,.84);
    return;
  }
  // Group rock and wood in outcrops away from junctions, using a shared seed for both engines.
  for(let i=0;i<105;i++){
    const x=(random()-.5)*1900,z=(random()-.5)*1900;
    if(roadDistance(routes,x,z)<53 || points.some(([u,v])=>Math.hypot(x-u,z-v)<92))continue;
    const type=map.id==='relay'?'Snag':'Outcrop';
    set(type,x,z,random()*6.28,.8+random()*(map.id==='relay'?.75:1.15));
    for(let j=0;j<3;j++){
      const a=random()*6.28,d=5+random()*12;
      set(map.id==='cinder' && j===0?'Brush':'Scree',x+Math.cos(a)*d,z+Math.sin(a)*d,random()*6.28,.9+random()*1.15);
    }
  }
}
