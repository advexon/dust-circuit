import * as T from 'three';
import { roadHeight } from './topography.js';

const segments = 320;
const rowSize = segments + 1;

// Keep the bottom edge under the road between samples, even on a crest.
// Reuse one buffer per match and leave it untouched during each hold phase.
export class StormWall extends T.Mesh {
  constructor() {
    const geometry = new T.CylinderGeometry(1, 1, 13, segments, 1, true);
    geometry.attributes.position.setUsage(T.DynamicDrawUsage);
    const material = new T.ShaderMaterial({
      transparent: true,
      depthWrite: false,
      side: T.DoubleSide,
      uniforms: { t: { value: 0 }, closing: { value: 0 } },
      vertexShader: `
        varying vec2 vUv;
        void main(){
          vUv=uv;
          gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);
        }`,
      fragmentShader: `
        varying vec2 vUv;
        uniform float t;
        uniform float closing;
        void main(){
          float h=max(0.,vUv.y-1./13.);
          float fade=1.-smoothstep(.0,.92,h);
          float floorLine=1.-smoothstep(.008,.042,h);
          float wave=pow(max(0.,cos(31.*h-2.8*t)),10.);
          float pulse=.5+.5*cos(t*4.4);
          vec3 tint=mix(vec3(1.,.31,.046),vec3(1.,.105,.023),closing);
          float opacity=fade*(.15+.13*wave+closing*.08*pulse)+.43*floorLine;
          gl_FragColor=vec4(tint,opacity);
          #include <colorspace_fragment>
        }`,
    });
    super(geometry, material);
    this.frustumCulled = false;
  }

  update(map, zone, time) {
    this.visible = zone.radius > 0;
    if (!this.visible) return;
    this.material.uniforms.t.value = time;
    this.material.uniforms.closing.value = zone.closing ? 1 : 0;
    if (map === this.terrain && this.position.x === zone.x && this.position.z === zone.z &&
        this.scale.x === zone.radius) return;
    this.terrain = map;
    this.position.set(zone.x, 0, zone.z);
    this.scale.set(zone.radius, 1, zone.radius);
    const positions = this.geometry.attributes.position;
    for (let i = 0; i < rowSize; i++) {
      const x = zone.x + positions.getX(i) * zone.radius;
      const z = zone.z + positions.getZ(i) * zone.radius;
      const road = roadHeight(map, x, z);
      positions.setY(i, road + 12);
      positions.setY(i + rowSize, road - 1);
    }
    positions.needsUpdate = true;
  }
}
