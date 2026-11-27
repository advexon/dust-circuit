import {districtHeight} from './districts.js';

export function roadHeight(map,x,z) {
  return districtHeight(map.id,x,z);
}

export function roadGrade(map,x,z,yaw) {
  const dx = Math.sin(yaw) * .1, dz = Math.cos(yaw) * .1;
  return (roadHeight(map,x+dx,z+dz) - roadHeight(map,x-dx,z-dz)) / .2;
}
