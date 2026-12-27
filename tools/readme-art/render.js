// Renders each [data-out] element of art.html into docs/assets/.
const fs = require('fs');
const path = require('path');
const { pathToFileURL } = require('url');
const { chromium } = require('playwright');

async function toWebp(page, png) {
  const url = await page.evaluate(async (b64) => {
    const img = new Image();
    img.src = 'data:image/png;base64,' + b64;
    await img.decode();
    const c = Object.assign(document.createElement('canvas'), { width: img.width, height: img.height });
    c.getContext('2d').drawImage(img, 0, 0);
    return c.toDataURL('image/webp', 0.92);
  }, png.toString('base64'));
  return Buffer.from(url.split(',')[1], 'base64');
}

(async () => {
  const only = process.argv.slice(2);
  const browser = await chromium.launch();
  const page = await browser.newPage({ viewport: { width: 1400, height: 1000 }, deviceScaleFactor: 2 });
  await page.goto(pathToFileURL(path.join(__dirname, 'art.html')).href);
  await page.evaluate(() => document.fonts.ready);
  const missing = await page.evaluate(() =>
    [...document.images].filter((i) => !i.naturalWidth).map((i) => i.src));
  if (missing.length) throw new Error('Missing images: ' + missing.join(', '));
  for (const el of await page.$$('[data-out]')) {
    const name = await el.getAttribute('data-out');
    if (only.length && !only.includes(name)) continue;
    // GitHub's social preview has to be a PNG or JPG under 1 MB, and is shown
    // at 1280x640. The README's own images are WebP, a tenth of the size.
    const social = name === 'social-preview';
    const shot = await el.screenshot(social ? { type: 'jpeg', quality: 93, scale: 'css' } : { omitBackground: true });
    const file = name + (social ? '.jpg' : '.webp');
    const data = social ? shot : await toWebp(page, shot);
    fs.writeFileSync(path.join(__dirname, '..', '..', 'docs', 'assets', file), data);
    console.log(`wrote docs/assets/${file} (${Math.round(data.length / 1024)} KB)`);
  }
  await browser.close();
})().catch((e) => { console.error(e); process.exit(1); });
