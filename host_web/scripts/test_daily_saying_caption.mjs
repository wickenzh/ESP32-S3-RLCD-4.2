// Caption field stays on one line; Restore stays clickable, gives feedback,
// and can generate a pack that omits the type-5 saying entry.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import vm from 'node:vm';

const root = new URL('../', import.meta.url);
const [html, css, app] = await Promise.all([
  readFile(new URL('index.html', root), 'utf8'),
  readFile(new URL('styles.css', root), 'utf8'),
  readFile(new URL('app.js', root), 'utf8')
]);

const restoreMarkup = html.match(/<button id="gallerySayingRestoreBtn"[^>]*>/);
assert(restoreMarkup, 'Restore button markup is missing');
assert(!/\sdisabled([\s>])/.test(restoreMarkup[0]), 'Restore button must be enabled in the default markup');
assert.match(html, /id="gallerySayingFeedback"/);

assert.match(app, /restore\.disabled = false;/);
assert.doesNotMatch(app, /restore\.disabled = !custom/);
assert.match(app, /restoreApiModeRequested = true/);
assert.match(app, /entries\.length === 0 && restoreApiModeRequested/);
assert.match(app, /\$\("#gallerySayingRestoreBtn"\)\.addEventListener\("click"/);
assert.match(app, /if \(input\) input\.value = "";/);
assert.doesNotMatch(app, /gallerySayingRestoreBtn[\s\S]{0,400}scrollIntoView/);
assert.doesNotMatch(app, /gallerySayingInput[\s\S]{0,200}scrollIntoView/);
assert.match(app, /hintNextStep\("#buildAssetsBtn"\)/);

const inputCssStart = css.indexOf('.saying-feature-row input {');
assert(inputCssStart >= 0, 'Caption input CSS is missing');
const inputCss = css.slice(inputCssStart, css.indexOf('}', inputCssStart));
assert.match(inputCss, /white-space:\s*nowrap/);
assert.match(inputCss, /overflow-x:\s*auto/);
assert.match(inputCss, /overflow-y:\s*hidden/);
assert.match(inputCss, /height:\s*36px/);
assert.match(inputCss, /max-height:\s*36px/);
assert.match(inputCss, /field-sizing:\s*fixed/);

assert.match(app, /const TYPE_DAILY_SAYING = 5;/);
assert.match(app, /if \(saying\) entries\.push\(makeTextAssetEntry\(TYPE_DAILY_SAYING, saying\)\);/);

const crcStart = app.indexOf('function makeCrc32Table() {');
const helperEnd = app.indexOf('\nfunction buildAssetPackage() {', crcStart);
assert(crcStart >= 0 && helperEnd > crcStart, 'Unable to extract daily-saying helpers');

const elements = new Map();
function mockInput(value = '') {
  return { value, classList: { toggle() {} } };
}
const input = mockInput('');
const status = { classList: { toggle() {} }, textContent: '' };
const feedback = { hidden: true, textContent: '' };
elements.set('#gallerySayingInput', input);
elements.set('#gallerySayingCount', { classList: { toggle() {} }, textContent: '' });
elements.set('#gallerySayingStatus', status);
elements.set('#gallerySayingFeedback', feedback);
elements.set('#gallerySayingRestoreBtn', { disabled: true });
elements.set('#customWeatherCity', { value: '' });
elements.set('#customOtaServer', { value: '' });

function $(id) { return elements.get(id); }
const context = vm.createContext({
  $,
  setText(element, render) { element.textContent = render(); },
  tr: (source) => String(source),
  TextEncoder,
  TextDecoder,
  URL,
  DataView,
  Uint8Array,
  ArrayBuffer,
  restoreApiModeRequested: false,
  generatedRestoreApiOnly: false,
  generatedAssetPackage: undefined,
  LocalizedError: class extends Error {}
});

vm.runInContext(
  [
    'const MAGIC_WCA1 = 0x31414357;',
    'const TYPE_MAIN_GIF = 1;',
    'const TYPE_GALLERY_IMAGE = 2;',
    'const TYPE_WEATHER_CITY = 3;',
    'const TYPE_OTA_MANIFEST_URL = 4;',
    'const TYPE_DAILY_SAYING = 5;',
    'const MAX_DAILY_SAYING_CHARS = 22;',
    'const MAX_DAILY_SAYING_BYTES = 159;',
    'const MAX_WEATHER_CITY_BYTES = 31;',
    'const MAX_OTA_MANIFEST_URL_BYTES = 255;',
    app.slice(crcStart, helperEnd)
  ].join('\n'),
  context
);

context.syncDailySayingControls();
assert.equal(elements.get('#gallerySayingRestoreBtn').disabled, false, 'Restore must stay enabled when the field is empty');
assert.equal(feedback.hidden, true);

input.value = '自定义底部文字';
context.syncDailySayingControls();
assert.equal(elements.get('#gallerySayingRestoreBtn').disabled, false, 'Restore must stay enabled when custom text is present');

elements.set('#customWeatherCity', { value: '杭州' });
elements.set('#customOtaServer', { value: '' });
const decodeText = (data) => new TextDecoder().decode(data);
input.value = '今晚月色真美';
let entries = context.collectCustomConfigEntries();
assert.equal(entries.some((entry) => entry.type === 5 && decodeText(entry.data) === '今晚月色真美'), true);

input.value = '';
context.restoreApiModeRequested = true;
context.syncDailySayingControls();
assert.match(status.textContent, /写入后恢复每日 API 获取/);
assert.equal(feedback.hidden, false);
assert.match(feedback.textContent, /请点击上方/);

entries = context.collectCustomConfigEntries();
assert.equal(entries.some((entry) => entry.type === 5), false, 'Clearing the caption must omit type 5 from the pack');
assert.equal(entries.length, 1);
assert.equal(entries[0].type, 3);

const cityEntry = entries[0];
const sayingEntry = context.makeTextAssetEntry(5, '今晚月色真美');
const packed = context.serializeAssetPackage([cityEntry, sayingEntry]);
const parsed = context.parseAssetPackage(packed);
assert.equal(parsed.entries.length, 2);
const stripped = context.packageWithoutDailySaying(parsed.entries);
assert.equal(stripped.changed, true);
assert.equal(stripped.entries.length, 1);
assert.equal(stripped.entries[0].type, 3);
const restored = context.parseAssetPackage(stripped.bytes);
assert.equal(restored.entries.some((entry) => entry.type === 5), false);
assert.equal(decodeText(restored.entries[0].data), decodeText(cityEntry.data));

const onlySaying = context.packageWithoutDailySaying([sayingEntry]);
assert.equal(onlySaying.changed, true);
assert.equal(onlySaying.entries.length, 0);
assert.equal(onlySaying.bytes.byteLength, 4096);
assert(onlySaying.bytes.every((value) => value === 0xFF));

const unchanged = context.packageWithoutDailySaying([cityEntry]);
assert.equal(unchanged.changed, false);

console.log('Image-clock caption layout, Restore feedback, and pack omission tests passed');
