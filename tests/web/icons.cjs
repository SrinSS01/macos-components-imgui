// Run with the same local server and Chromium flags as smoke.cjs.
const {chromium} = require('playwright');
const assert = require('node:assert/strict');

async function test(browser) {
  const page = await browser.newPage({
    viewport: {width:1140, height:764}, deviceScaleFactor:1,
    permissions:['clipboard-read', 'clipboard-write']
  });
  const errors = [];
  page.on('pageerror', error => errors.push(String(error)));
  page.setDefaultTimeout(90000);
  // The WebGPU host skips animation callbacks when two frames are in
  // flight. Count actual ImGui frames so a click cannot land mid-transition.
  await page.route('**/index.html*', async route => {
    const response = await route.fetch();
    const body = (await response.text()).replace('if (++frames ===',
        'window.renderCount = frames + 1; if (++frames ===');
    await route.fulfill({response, body});
  });
  await page.goto('http://127.0.0.1:8765/index.html?page=Icons&appearance=dark');
  await page.waitForFunction(() => document.body.dataset.state === 'ready');
  assert.match(await page.title(), /^Icons/);
  console.log('Icons', await page.getAttribute('body', 'data-renderer'));
  const click = (x,y) => page.mouse.click(x,y,{delay:180});
  async function copy(x,y,expected) {
    await click(x,y);
    await page.waitForFunction(async text => await navigator.clipboard.readText() === text,
                               expected);
    console.log('Copied', expected);
  }
  async function search(query) {
    await click(360,93);
    await page.waitForFunction(() => document.activeElement.tagName === 'TEXTAREA');
    await page.keyboard.press(process.platform === 'darwin' ? 'Meta+a' : 'Control+a');
    await page.keyboard.insertText(query);
    await settle(3);
  }
  async function settle(count = 6) {
    const start = await page.evaluate(() => [window.renderCount, performance.now()]);
    await page.waitForFunction(([frames, time, count]) =>
        window.renderCount >= frames + count && performance.now() - time > 550,
        [...start, count]);
  }
  await click(319,215); // open first tile
  await settle();
  await click(920,395); // blank pane above live tiles
  await copy(980,681,'square.and.arrow.up');
  await copy(980,721,'MacUI::icons().draw(ui, "square.and.arrow.up", box, ui.theme.ink(), MacUI::IconWeight::Regular);');
  await click(540,136); // weight
  await settle();
  await click(540,214); // Bold
  await settle();
  await search('U+E0CA');
  await copy(980,721,'MacUI::icons().draw(ui, "square.and.arrow.up", box, ui.theme.ink(), MacUI::IconWeight::Bold);');
  await search('U+F0854'); // supplementary PUA, previously unavailable
  await copy(980,681,'zzz');
  await copy(980,721,'MacUI::icons().draw(ui, "zzz", box, ui.theme.ink(), MacUI::IconWeight::Bold);');
  await click(1084,35); // Done
  await settle();
  await click(1060,93); // Preview
  await settle();
  await search('LyricsBubble');
  await copy(980,681,'quote.bubble');
  await copy(975,636,'IconGlyph::LyricsBubble');
  await search('Open Audio File shortcut');
  await copy(980,681,'command');
  assert.deepEqual(errors, []);
}

(async () => {
  const browser = await chromium.launch({args: process.argv.slice(2)});
  try { await test(browser); } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
