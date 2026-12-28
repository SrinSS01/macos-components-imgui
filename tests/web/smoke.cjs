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
    await page.mouse.click(85,256);
    await expectPage('Controls');
    await page.mouse.click(75,60);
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
    // Comparison holds the glass backdrop still for a byte-for-byte check.
    // The host window buttons are decorative in the browser, even while
    // sidebar rows pass beneath them. The sidebar toggle is still live.
    const lights = () => page.screenshot({clip:{x:16,y:16,width:68,height:22}});
    const idle = await lights();
    for (const x of [27,50,73]) {
      await page.mouse.click(x,27);
      assert.ok(idle.equals(await lights()), 'Web lights changed on click');
    }
    await page.mouse.click(197,27);
    await page.waitForTimeout(650);
    await capture('closed');
    await page.mouse.click(119,27);
    await page.waitForTimeout(650);
    const sidebar = () => page.screenshot({clip:{x:20,y:100,width:165,height:540}});
    const atTop = await sidebar();
    await page.mouse.move(108,330);
    await page.mouse.wheel(0,112);
    await page.waitForTimeout(850);
    assert.ok(!atTop.equals(await sidebar()), 'Sidebar did not scroll');
    await capture('sidebar');
    await page.mouse.click(92,719);
    await expectPage('Comparison');
    await page.mouse.wheel(0,500);
    await page.waitForTimeout(850);
    await page.mouse.click(95,686);
    await expectPage('Appearance');
    // The search box must accept text at the same position after scrolling.
    await page.mouse.click(75,60);
    await page.waitForFunction(() => document.activeElement.tagName === 'TEXTAREA');
    await page.keyboard.insertText('Buttons');
    await page.keyboard.press('Enter');
    await expectPage('Buttons');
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
