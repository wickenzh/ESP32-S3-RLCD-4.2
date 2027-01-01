// Incremental asset-pack writes merge by type: present types replace,
// missing types are kept, and a failed device read must not wipe.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import vm from 'node:vm';

const root = new URL('../', import.meta.url);
const app = await readFile(new URL('app.js', root), 'utf8');

assert.match(app, /function mergeAssetPackageEntries\(/);
assert.match(app, /function composeIncrementalAssetPack\(/);
assert.match(app, /async function readDeviceAssetPackage\(/);
assert.match(app, /const devicePack = await readDeviceAssetPackage\(/);
assert.match(app, /composeIncrementalAssetPack\(devicePack, generatedAssetPackage\)/);
assert.match(app, /appendWriteLog\(`\[\$\{nowText\(\)\}\] \$\{describeIncrementalAssetWrite\(resolved\)\}\\n`\)/);
assert.match(app, /开始写入资源，将先读取设备上已有资源并按类型合并，未包含的类型会保留/);
assert.match(app, /已取消写入，以免覆盖其它自定义资源/);

const writeStart = app.indexOf('async function writeAssets() {');
const writeEnd = app.indexOf('async function eraseAssets() {', writeStart);
const eraseEnd = app.indexOf('async function writeFirmware(', writeEnd);
assert(writeStart >= 0 && writeEnd > writeStart && eraseEnd > writeEnd, 'Unable to extract write/erase functions');
const writeSource = app.slice(writeStart, writeEnd);
const eraseSource = app.slice(writeEnd, eraseEnd);

const restoreBlock = writeSource.slice(writeSource.indexOf('if (generatedRestoreApiOnly) {'), writeSource.indexOf('} else if (generatedAssetPackage.byteLength'));
const mergeBlock = writeSource.slice(writeSource.indexOf('} else {'), writeSource.indexOf('if (data.byteLength > assetPartition.size)'));
assert.match(restoreBlock, /readDevicePackOmittingSaying\(/);
assert.doesNotMatch(restoreBlock, /composeIncrementalAssetPack|readDeviceAssetPackage/);
assert.match(mergeBlock, /readDeviceAssetPackage\(/);
assert.match(mergeBlock, /composeIncrementalAssetPack\(/);
assert.match(writeSource, /catch \(error\) \{[\s\S]*return;/);
assert.match(eraseSource, /new Uint8Array\(4096\)\.fill\(0xFF\)/);
assert.match(eraseSource, /资源分区已清空，设备会回退到内置素材/);

const downloadStart = app.indexOf('function downloadAssets() {');
const downloadEnd = app.indexOf('\nfunction ', downloadStart + 1);
assert.match(app.slice(downloadStart, downloadEnd), /new Blob\(\[generatedAssetPackage\]/);
assert.doesNotMatch(app.slice(downloadStart, downloadEnd), /composeIncrementalAssetPack|readDeviceAssetPackage/);

const crcStart = app.indexOf('function makeCrc32Table() {');
const helperEnd = app.indexOf('\nfunction buildAssetPackage() {', crcStart);
assert(crcStart >= 0 && helperEnd > crcStart, 'Unable to extract asset-pack helpers');

const context = vm.createContext({
  tr: (source, ...values) => {
    const template = Array.isArray(source) ? source.join('{0}').replace(/\{0\}([^]*?)(?=\{0\}|$)/, (_, rest) => `{1}${rest}`) : String(source);
    // Recreate tagged-template interpolation the same way as a simple join.
    if (Array.isArray(source)) {
      return source.reduce((text, part, index) => text + part + (index < values.length ? values[index] : ''), '');
    }
    return template;
  },
  TextEncoder,
  TextDecoder,
  DataView,
  Uint8Array,
  ArrayBuffer,
  LocalizedError: class extends Error {}
});

vm.runInContext(
  [
    'const MAX_ASSETS_SIZE = 2 * 1024 * 1024;',
    'const MAGIC_WCA1 = 0x31414357;',
    'const TYPE_MAIN_GIF = 1;',
    'const TYPE_GALLERY_IMAGE = 2;',
    'const TYPE_WEATHER_CITY = 3;',
    'const TYPE_OTA_MANIFEST_URL = 4;',
    'const TYPE_DAILY_SAYING = 5;',
    app.slice(crcStart, helperEnd)
  ].join('\n'),
  context
);

function textEntry(type, text, index = 0) {
  return context.makeTextAssetEntry(type, text);
}

function binaryEntry(type, label, index = 0) {
  return {
    type,
    index,
    width: type === 2 ? 220 : 84,
    height: type === 2 ? 208 : 84,
    frameCount: type === 1 ? 60 : 1,
    bytesPerRow: type === 2 ? 28 : 0,
    data: new TextEncoder().encode(label)
  };
}

function fromVm(value) {
  return JSON.parse(JSON.stringify(value));
}

function typesOf(entries) {
  return fromVm([...entries].map((entry) => entry.type));
}

function textOf(entries, type) {
  return fromVm([...entries].filter((entry) => entry.type === type).map((entry) => new TextDecoder().decode(entry.data)));
}

const TYPE_GIF = 1;
const TYPE_STILL = 2;
const TYPE_CITY = 3;
const TYPE_OTA = 4;
const TYPE_CAPTION = 5;

const gif = binaryEntry(TYPE_GIF, 'gif-v1');
const stills = [binaryEntry(TYPE_STILL, 'still-a', 0), binaryEntry(TYPE_STILL, 'still-b', 1)];
const caption = textEntry(TYPE_CAPTION, '今晚月色真美');
const city = textEntry(TYPE_CITY, '杭州');
const ota = textEntry(TYPE_OTA, 'https://example.test/firmware/latest.json');

const deviceEntries = [gif, ...stills, city, ota, caption];

// Stills-only write keeps GIF, caption, city, and OTA.
const stillsOnly = context.mergeAssetPackageEntries(deviceEntries, [binaryEntry(TYPE_STILL, 'still-new', 0)]);
assert.deepEqual(fromVm(stillsOnly.keptTypes).sort(), [TYPE_GIF, TYPE_CITY, TYPE_OTA, TYPE_CAPTION].sort());
assert.deepEqual(fromVm(stillsOnly.replacedTypes), [TYPE_STILL]);
assert.deepEqual(textOf(stillsOnly.entries, TYPE_STILL), ['still-new']);
assert.deepEqual(textOf(stillsOnly.entries, TYPE_GIF), ['gif-v1']);
assert.deepEqual(textOf(stillsOnly.entries, TYPE_CAPTION), ['今晚月色真美']);
assert.equal(stillsOnly.merged, true);

// GIF-only write keeps stills and caption.
const gifOnly = context.mergeAssetPackageEntries(deviceEntries, [binaryEntry(TYPE_GIF, 'gif-v2')]);
assert.deepEqual(textOf(gifOnly.entries, TYPE_GIF), ['gif-v2']);
assert.deepEqual(textOf(gifOnly.entries, TYPE_STILL), ['still-a', 'still-b']);
assert.deepEqual(textOf(gifOnly.entries, TYPE_CAPTION), ['今晚月色真美']);
assert.ok(gifOnly.keptTypes.includes(TYPE_STILL) && gifOnly.keptTypes.includes(TYPE_CAPTION));

// Caption-only write keeps GIF and stills, and replaces the old caption only.
const captionOnly = context.mergeAssetPackageEntries(deviceEntries, [textEntry(TYPE_CAPTION, '明天天气怎么样')]);
assert.deepEqual(textOf(captionOnly.entries, TYPE_CAPTION), ['明天天气怎么样']);
assert.deepEqual(textOf(captionOnly.entries, TYPE_GIF), ['gif-v1']);
assert.deepEqual(textOf(captionOnly.entries, TYPE_STILL), ['still-a', 'still-b']);
assert.deepEqual(fromVm(captionOnly.replacedTypes), [TYPE_CAPTION]);
assert.ok(!captionOnly.keptTypes.includes(TYPE_CAPTION));

// Weather city and OTA URL follow the same type-level replace/keep rule.
const cityOnly = context.mergeAssetPackageEntries(deviceEntries, [textEntry(TYPE_CITY, '上海')]);
assert.deepEqual(textOf(cityOnly.entries, TYPE_CITY), ['上海']);
assert.deepEqual(textOf(cityOnly.entries, TYPE_OTA), ['https://example.test/firmware/latest.json']);
assert.deepEqual(textOf(cityOnly.entries, TYPE_CAPTION), ['今晚月色真美']);

const otaOnly = context.mergeAssetPackageEntries(deviceEntries, [textEntry(TYPE_OTA, 'https://ota.example/latest.json')]);
assert.deepEqual(textOf(otaOnly.entries, TYPE_OTA), ['https://ota.example/latest.json']);
assert.deepEqual(textOf(otaOnly.entries, TYPE_CITY), ['杭州']);

// New stills replace all existing stills, not just matching indexes.
const replacementStills = context.mergeAssetPackageEntries(
  deviceEntries,
  [binaryEntry(TYPE_STILL, 'only-one', 0)]
);
assert.equal(replacementStills.entries.filter((entry) => entry.type === TYPE_STILL).length, 1);
assert.deepEqual(textOf(replacementStills.entries, TYPE_STILL), ['only-one']);

// Round-trip the merged pack through the existing WCA1 parser/serializer.
const packed = context.serializeAssetPackage(captionOnly.entries);
const parsed = context.parseAssetPackage(packed);
assert.equal(parsed.entries.length, captionOnly.entries.length);
assert.deepEqual(typesOf(parsed.entries), typesOf(captionOnly.entries));
assert.deepEqual(textOf(parsed.entries, TYPE_CAPTION), ['明天天气怎么样']);
assert.deepEqual(textOf(parsed.entries, TYPE_STILL), ['still-a', 'still-b']);

// composeIncrementalAssetPack: no device pack writes the incoming pack as-is.
const incomingCaption = context.serializeAssetPackage([textEntry(TYPE_CAPTION, '固定文字')]);
const noPack = context.composeIncrementalAssetPack({ empty: true }, incomingCaption);
assert.equal(noPack.kind, 'no-device-pack');
assert.equal(noPack.data, incomingCaption);

const missing = context.composeIncrementalAssetPack(undefined, incomingCaption);
assert.equal(missing.kind, 'no-device-pack');
assert.equal(missing.data, incomingCaption);

const merged = context.composeIncrementalAssetPack({ empty: false, entries: deviceEntries }, incomingCaption);
assert.equal(merged.kind, 'merged');
assert.notEqual(merged.data, incomingCaption);
const mergedParsed = context.parseAssetPackage(merged.data);
assert.deepEqual(textOf(mergedParsed.entries, TYPE_CAPTION), ['固定文字']);
assert.deepEqual(textOf(mergedParsed.entries, TYPE_GIF), ['gif-v1']);
assert.deepEqual(textOf(mergedParsed.entries, TYPE_STILL), ['still-a', 'still-b']);
assert.match(context.describeIncrementalAssetWrite(merged), /合并后写入：.*保留.*更新底部文字/);

// If every incoming type already exists, and no other types remain, write the incoming pack.
const allTypesIncoming = context.serializeAssetPackage(deviceEntries.map((entry) => (
  entry.type === TYPE_CAPTION ? textEntry(TYPE_CAPTION, '新的底部') : entry
)));
const replacedAll = context.composeIncrementalAssetPack({ empty: false, entries: deviceEntries }, allTypesIncoming);
assert.equal(replacedAll.kind, 'replace-all-present-types');
assert.equal(replacedAll.data, allTypesIncoming);

// Only an erased header can safely be treated as an empty partition.
const erased = new Uint8Array(24).fill(0xFF);
assert.equal(context.inspectAssetPackageHeader(erased, 0x200000).status, 'empty');
assert.equal(context.inspectAssetPackageHeader(new Uint8Array(8), 0x200000).status, 'incomplete');
assert.equal(context.inspectAssetPackageHeader(undefined, 0x200000).status, 'incomplete');
const validHeader = incomingCaption.slice(0, 24);
assert.equal(context.inspectAssetPackageHeader(validHeader, 0x200000).status, 'ok');
assert.equal(context.inspectAssetPackageHeader(validHeader, 0x200000).totalSize, incomingCaption.byteLength);
const tooLarge = Uint8Array.from(validHeader);
new DataView(tooLarge.buffer).setUint32(12, 0x300000, true);
assert.equal(context.inspectAssetPackageHeader(tooLarge, 0x200000).status, 'invalid');
assert.equal(context.inspectAssetPackageHeader(new Uint8Array(24), 0x200000).status, 'invalid');
const badCrc = Uint8Array.from(incomingCaption);
badCrc[badCrc.length - 1] ^= 1;
assert.equal(context.parseAssetPackage(badCrc), undefined);
assert.match(app, /if \(!parsed\) throw cannotReadDevicePackError\(\);/);

// Restore helper still drops only type 5 and keeps the rest.
const stripped = context.packageWithoutDailySaying(deviceEntries);
assert.equal(stripped.changed, true);
assert.equal(stripped.entries.some((entry) => entry.type === TYPE_CAPTION), false);
assert.equal(stripped.entries.some((entry) => entry.type === TYPE_GIF), true);
assert.equal(stripped.entries.some((entry) => entry.type === TYPE_STILL), true);
assert.equal(context.parseAssetPackage(stripped.bytes).entries.some((entry) => entry.type === TYPE_CAPTION), false);

console.log('Incremental asset-pack merge tests passed');
