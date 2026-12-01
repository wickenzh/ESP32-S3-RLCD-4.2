// Caption field stays on one line; Restore stays clickable and only omits
// the type-5 saying entry from a normal generated pack.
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

assert.match(app, /restore\.disabled = false;/);
assert.doesNotMatch(app, /restore\.disabled = !custom/);
assert.match(app, /\$\("#gallerySayingRestoreBtn"\)\.addEventListener\("click"/);
assert.match(app, /if \(input\) input\.value = "";/);
assert.doesNotMatch(app, /gallerySayingRestoreBtn[\s\S]{0,400}scrollIntoView/);
assert.doesNotMatch(app, /gallerySayingInput[\s\S]{0,200}scrollIntoView/);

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

const helperStart = app.indexOf('function utf8Bytes(text) {');
const helperEnd = app.indexOf('\nfunction buildAssetPackage() {', helperStart);
assert(helperStart >= 0 && helperEnd > helperStart, 'Unable to extract daily-saying helpers');

const elements = new Map();
function mockInput(value = '') {
  return { value, classList: { toggle() {} } };
}
const input = mockInput('');
elements.set('#gallerySayingInput', input);
elements.set('#gallerySayingCount', { classList: { toggle() {} }, textContent: '' });
elements.set('#gallerySayingStatus', { classList: { toggle() {} }, textContent: '' });
elements.set('#gallerySayingRestoreBtn', { disabled: true });
elements.set('#customWeatherCity', { value: '' });
elements.set('#customOtaServer', { value: '' });

function $(id) { return elements.get(id); }
const context = vm.createContext({
  $,
  setText(element, render) { element.textContent = render(); },
  tr: (source) => String(source),
  TextEncoder,
  URL,
  LocalizedError: class extends Error {}
});

vm.runInContext(
  [
    'const TYPE_WEATHER_CITY = 3;',
    'const TYPE_OTA_MANIFEST_URL = 4;',
    'const TYPE_DAILY_SAYING = 5;',
    'const MAX_DAILY_SAYING_CHARS = 22;',
    'const MAX_DAILY_SAYING_BYTES = 159;',
    'const MAX_WEATHER_CITY_BYTES = 31;',
    'const MAX_OTA_MANIFEST_URL_BYTES = 255;',
    app.slice(helperStart, helperEnd)
  ].join('\n'),
  context
);

context.syncDailySayingControls();
assert.equal(elements.get('#gallerySayingRestoreBtn').disabled, false, 'Restore must stay enabled when the field is empty');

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
entries = context.collectCustomConfigEntries();
assert.equal(entries.some((entry) => entry.type === 5), false, 'Clearing the caption must omit type 5 from the pack');
assert.equal(entries.length, 1);
assert.equal(entries[0].type, 3);

console.log('Image-clock caption layout, always-on Restore, and pack omission tests passed');
