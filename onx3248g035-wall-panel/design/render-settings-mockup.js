const fs = require('fs');
const { chromium } = require('playwright');
const lucide = require('lucide');

const input = process.argv[2];
const output = process.argv[3];
const source = fs.readFileSync(input, 'utf8');
const iconMap = {
  wifi: lucide.Wifi,
  'sliders-horizontal': lucide.SlidersHorizontal,
  database: lucide.Database,
  cable: lucide.Cable,
  'sun-moon': lucide.SunMoon,
  activity: lucide.Activity,
};

function svg(name) {
  const children = iconMap[name].map(([tag, attrs]) =>
    `<${tag} ${Object.entries(attrs).map(([key, value]) => `${key}="${value}"`).join(' ')}></${tag}>`
  ).join('');
  return `<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${children}</svg>`;
}

let html = source.replace(/<i data-lucide="([^"]+)"(?: aria-hidden="true")?><\/i>/g,
  (_, name) => svg(name));
html = `<!doctype html><html><head><meta charset="utf-8"><style>html,body{margin:0;background:#180704}.viz-carousel>section[hidden]{display:none}</style></head><body>${html}</body></html>`;

(async () => {
  const browser = await chromium.launch({ headless: true });
  const page = await browser.newPage({ viewport: { width: 360, height: 560 }, deviceScaleFactor: 3.2 });
  await page.setContent(html, { waitUntil: 'load' });
  const screen = page.locator('[data-variant="Tegeloverzicht"] .screen');
  await screen.screenshot({ path: output });
  await browser.close();
})();
