// Contract checks for the resource-writing prerequisite gate.
import assert from 'node:assert/strict';
import vm from 'node:vm';
import { readFileSync } from 'node:fs';

const html = readFileSync(new URL('../index.html', import.meta.url), 'utf8');
const app = readFileSync(new URL('../app.js', import.meta.url), 'utf8');
assert.match(html, /id="writerLockedNotice"/);
assert.match(html, /id="goToAssetsFromWriterBtn"/);
assert.match(html, /id="assetBaudRate" disabled/);
assert.match(html, /id="selectAssetDeviceBtn"[^>]*disabled/);
assert.match(html, /资源包尚未生成/);
assert.match(app, /const hasPackage = Boolean\(generatedAssetPackage\)/);
assert.match(app, /\$\("#writerLockedNotice"\)\.hidden = hasPackage/);
assert.match(app, /\$\("#selectAssetDeviceBtn"\)\.disabled = !\(hasSerial && hasPackage\)/);
assert.match(app, /goToAssetsFromWriterBtn/);
console.log('Resource writer prerequisite gate and guidance contract passed.');

const actions = {};
const ctx = vm.createContext({
  PARTITION_TABLE_SIZE:4096, PARTITION_TABLE_OFFSET:32768, DataView, TextDecoder,
  deviceBusy:false, updateAssetWriteButtons(){}, updateFirmwareInstallSummary(){},
  $:id=>({addEventListener:(_,fn)=>{actions[id]=fn;}}),
  LocalizedError:class extends Error{}, tr:String
});
vm.runInContext(app.slice(app.indexOf('function parsePartitionTable('),app.indexOf('function partitionTypeText(')) +
  app.slice(app.indexOf('function bindDeviceAction('),app.indexOf('function formatFirmwareBuildTime(')),ctx);
const bytes=new Uint8Array(4096).fill(255);
const view=new DataView(bytes.buffer);
for (const [i,name] of ['ota_0','assets'].entries()) {
  const base=i*32;
  view.setUint16(base,0x50aa,true);
  view.setUint8(base+2,i);
  view.setUint8(base+3,i ? 0x40 : 0x10);
  view.setUint32(base+4,65536*(i+1),true);
  view.setUint32(base+8,65536,true);
  bytes.set(new TextEncoder().encode(name+'\0'),base+12);
}
const parts=ctx.parsePartitionTable(bytes);
assert(ctx.safeAssetLayout(bytes,parts,262144));
assert(!ctx.safeAssetLayout(bytes.subarray(0,64),parts,262144));
assert(!ctx.safeAssetLayout(bytes,parts,131072));
const target={device:{},identity:{table:bytes,capacity:262144,mac:'board-A'},partition:parts[1],bytes:new Uint8Array(1),restore:false};
Object.assign(ctx,{assetPartitionVerified:true,assetIdentity:target.identity,assetDevicePort:target.device,
  assetPartition:target.partition,generatedAssetPackage:target.bytes,generatedRestoreApiOnly:false});
const loader={chip:{readMac:async()=>'board-A'},getFlashSize:async()=>256,readFlash:async()=>bytes};
await ctx.verifyAssetTarget(loader,'ESP32-S3',target);
loader.chip.readMac=async()=>'board-B';
await assert.rejects(ctx.verifyAssetTarget(loader,'ESP32-S3',target));
loader.chip.readMac=async()=>'board-A';
ctx.generatedAssetPackage=new Uint8Array(2);
await assert.rejects(ctx.verifyAssetTarget(loader,'ESP32-S3',target));
parts[1].address=parts[0].address;
assert(!ctx.safeAssetLayout(bytes,parts,262144));
let done, erases=0;
ctx.bindDeviceAction('write',()=>new Promise(resolve=>{done=resolve;}));
ctx.bindDeviceAction('erase',async()=>{++erases;});
const active=actions.write();
await actions.erase();
assert.equal(erases,0);
done();
await active;
await actions.erase();
assert.equal(erases,1);
