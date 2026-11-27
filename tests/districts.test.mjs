import test from 'node:test';
import assert from 'node:assert/strict';
import {MAPS} from '../src/maps.js';
import {createMatch,zoneAt} from '../src/simulation.js';

// Rasterize collision footprints with buggy clearance, then drive a connected search
// from the grid to every named yard and pickup. Geometry and gameplay share these positions.
for(const map of MAPS) test(map.name+' connects its outer districts and supply stops',()=>{
  const step=4,half=1000,side=2*half/step+1;
  const cells=new Uint8Array(side*side);
  const coord=i=>i*step-half;
  const index=x=>Math.round((x+half)/step);
  const opening=zoneAt(0).radius;
  for(let j=0;j<side;j++)for(let i=0;i<side;i++)
    if(coord(i)**2+coord(j)**2>opening**2)cells[j*side+i]=1;
  for(const {x,z,r} of map.rocks){
    const radius=r+1.7;
    for(let j=index(z-radius)-1;j<=index(z+radius)+1;j++)
      for(let i=index(x-radius)-1;i<=index(x+radius)+1;i++)
        if(i>=0&&i<side&&j>=0&&j<side&&(coord(i)-x)**2+(coord(j)-z)**2<radius**2)
          cells[j*side+i]=1;
  }
  const start=createMatch(704,map.id).rigs[0];
  const first=index(start.z)*side+index(start.x);
  assert.equal(cells[first],0);
  const queue=new Int32Array(cells.length);
  queue[0]=first;cells[first]=2;
  let count=1;
  for(let i=0;i<count;i++){
    const k=queue[i], col=k%side;
    for(const next of [col?k-1:-1,col<side-1?k+1:-1,k-side,k+side]){
      if(next<0||next>=cells.length||cells[next]!==0)continue;
      cells[next]=2;queue[count++]=next;
    }
  }
  assert.equal(zoneAt(0).radius,900);
  assert.equal(map.district.sites.length,7);
  assert.ok(map.district.props.length+map.formations.length>=450);
  const stops=[...map.district.sites.map(([,x,z])=>[x,z]),...map.supplies];
  for(const [x,z] of stops){
    const mx=index(x),mz=index(z);
    // Allow the same drive-over reach as the pickup, including a cell's rounding error.
    assert.ok([-1,0,1].some(i=>[-1,0,1].some(j=>cells[(mz+j)*side+mx+i]===2&&Math.hypot(coord(mx+i)-x,coord(mz+j)-z)<4.4)),`unreachable stop at ${x}, ${z}`);
  }
  assert.ok(map.district.sites.some(([,x,z])=>Math.hypot(x-start.x,z-start.z)>1200));
});
