// Reads the CC0 base figure (cc0/Superhero_Male_FullBody.gltf, Quaternius' Universal Base Characters, CC0 1.0): its
// meshes, their skin weights and the rig's joints in world space.
import { readFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
const HERE = dirname(fileURLToPath(import.meta.url));
const CT = { 5126: Float32Array, 5125: Uint32Array, 5123: Uint16Array, 5121: Uint8Array }, NC = { SCALAR: 1, VEC2: 2, VEC3: 3, VEC4: 4, MAT4: 16 };
export function readBase(name = 'Superhero_Male_FullBody') {
  const j = JSON.parse(readFileSync(join(HERE, 'cc0', name + '.gltf'), 'utf8')), bin = readFileSync(join(HERE, 'cc0', j.buffers[0].uri));
  const rd = (i) => {
    const a = j.accessors[i], v = j.bufferViews[a.bufferView], T = CT[a.componentType], n = NC[a.type], off = bin.byteOffset + (v.byteOffset ?? 0) + (a.byteOffset ?? 0);
    const stride = v.byteStride && v.byteStride !== n * T.BYTES_PER_ELEMENT ? v.byteStride : 0;
    if (!stride) return new T(bin.buffer.slice(off, off + a.count * n * T.BYTES_PER_ELEMENT));
    const out = new T(a.count * n), dv = new DataView(bin.buffer, off);
    for (let i2 = 0; i2 < a.count; i2++) for (let k = 0; k < n; k++) out[i2 * n + k] = T === Float32Array ? dv.getFloat32(i2 * stride + k * 4, true) : T === Uint16Array ? dv.getUint16(i2 * stride + k * 2, true) : T === Uint8Array ? dv.getUint8(i2 * stride + k) : dv.getUint32(i2 * stride + k * 4, true);
    return out;
  };
  const skin = j.skins[0], names = skin.joints.map((n) => j.nodes[n].name);
  const ibm = rd(skin.inverseBindMatrices);
  // a joint's world place at bind: the inverse of its inverse bind matrix; only the translation is needed, and the axes
  const joints = {};
  names.forEach((nm, i) => {
    const m = ibm.subarray(i * 16, i * 16 + 16);
    // inverse of a rigid (maybe scaled) matrix: R^T, -R^T t
    const R = [[m[0], m[4], m[8]], [m[1], m[5], m[9]], [m[2], m[6], m[10]]], t = [m[12], m[13], m[14]];
    const s2 = R.map((r) => r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
    // columns of m are the inverse's rows scaled; world pos = -M3^-1 t
    const det = (a) => a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0]) + a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
    const D = det(R), inv = [
      [(R[1][1] * R[2][2] - R[1][2] * R[2][1]) / D, (R[0][2] * R[2][1] - R[0][1] * R[2][2]) / D, (R[0][1] * R[1][2] - R[0][2] * R[1][1]) / D],
      [(R[1][2] * R[2][0] - R[1][0] * R[2][2]) / D, (R[0][0] * R[2][2] - R[0][2] * R[2][0]) / D, (R[0][2] * R[1][0] - R[0][0] * R[1][2]) / D],
      [(R[1][0] * R[2][1] - R[1][1] * R[2][0]) / D, (R[0][1] * R[2][0] - R[0][0] * R[2][1]) / D, (R[0][0] * R[1][1] - R[0][1] * R[1][0]) / D]];
    void s2;
    joints[nm] = { pos: inv.map((r) => -(r[0] * t[0] + r[1] * t[1] + r[2] * t[2])), index: i };
  });
  const parent = {};
  j.nodes.forEach((n, ni) => { for (const c of n.children || []) parent[j.nodes[c].name] = n.name; void ni; });
  const meshes = [];
  for (const n of j.nodes) if (n.mesh !== undefined) for (const p of j.meshes[n.mesh].primitives) {
    meshes.push({ name: j.meshes[n.mesh].name, material: j.materials[p.material].name, pos: rd(p.attributes.POSITION), nrm: rd(p.attributes.NORMAL), uv: rd(p.attributes.TEXCOORD_0),
      joints: rd(p.attributes.JOINTS_0), weights: rd(p.attributes.WEIGHTS_0), idx: rd(p.indices), node: n });
  }
  return { names, joints, parent, meshes };
}
