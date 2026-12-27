// Run against the locally served web preset with Playwright's Chromium.
const {chromium} = require('playwright');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const expected = process.env.MACUI_EXPECT_RENDERER;
const output = 'build-web/smoke/' + (expected || 'auto');
const url = 'http://127.0.0.1:8765/';

async function test(browser) {
  fs.mkdirSync(output, {recursive: true});
  const page = await browser.newPage({viewport: {width:1140, height:764}, deviceScaleFactor:1});
  page.setDefaultTimeout(60000);
  const errors = [];
  if (process.env.MACUI_NO_ADAPTER) {
    await page.addInitScript(() => {
      Object.defineProperty(navigator, 'gpu', {value: {requestAdapter: async () => null}});
    });
  }
  if (process.env.MACUI_NO_WEBGL) {
    await page.addInitScript(() => {
      const getContext = HTMLCanvasElement.prototype.getContext;
      HTMLCanvasElement.prototype.getContext = function(type, ...options) {
        return type === 'webgl2' ? null : getContext.call(this, type, ...options);
      };
    });
  }
  page.on('pageerror', e => errors.push(String(e)));
  page.on('console', msg => { if (msg.type() === 'error') errors.push(msg.text()); });
  const capture = name => page.screenshot({path: output + '/' + name + '.png'});
  async function expectPage(name) {
    await page.waitForFunction(name => document.body.dataset.state === 'error' ||
      (document.body.dataset.state === 'ready' && document.title.startsWith(name)), name);
    assert.equal(await page.getAttribute('body','data-state'), 'ready', await page.innerText('body'));
    const renderer = await page.getAttribute('body', 'data-renderer');
    if (expected) assert.equal(renderer, expected);
    console.log(await page.title(), renderer);
  }
  try {
    await page.goto(url);
    await expectPage('Liquid Glass');
    if (process.env.MACUI_NO_ADAPTER)
      assert.match(await page.getAttribute('body', 'data-fallback'), /adapter/);
    await capture('lab');
    await page.mouse.click(85,265);
    await expectPage('Controls');
    await page.mouse.click(75,78);
    await page.waitForFunction(() => document.activeElement.tagName === 'TEXTAREA');
    await page.keyboard.insertText('Scroll Edge');
    await page.keyboard.press('Enter');
    await expectPage('Scroll Edge');
    // Sample the rows only, excluding the cursor, toolbar and performance counters.
    const rows = () => page.screenshot({clip:{x:260,y:160,width:450,height:410}});
    const before = await rows();
    await page.mouse.move(650,340);
    await page.mouse.wheel(0,360);
    const deadline = Date.now() + 15000;
    while (before.equals(await rows())) {
      assert.ok(Date.now() < deadline, 'Wheel did not change the list');
      await page.waitForTimeout(150);
    }
    await capture('scroll');
    await page.goto(url + '?page=Comparison&appearance=dark');
    await expectPage('Comparison');
    await capture('comparison');
    assert.deepEqual(errors, []);
  } catch (error) {
    console.error('At', await page.title(), errors);
    await capture('error');
    throw error;
  }
}

(async () => {
  const browser = await chromium.launch({args: process.argv.slice(2)});
  try { await test(browser); } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
