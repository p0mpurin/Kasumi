# README art

The header, service cards, feature tiles, diagram and social preview on
Kasumi's GitHub page are drawn by `art.html` from the artwork in `art/`
(made with GPT) and the real screenshots in `docs/screenshots/`. The text is
added here, so the artwork has none. To change an image, edit `art.html` or
replace a picture, and run:

```sh
cd tools/readme-art
npm install
npx playwright install chromium   # the first time only
node render.js                    # or: node render.js readme-header
```

It writes to `docs/assets/`. Every element in `art.html` with a `data-out`
name becomes one image, at twice its size on the page.

`social-preview.jpg` isn't used by the README: upload it on GitHub under
Settings > General > Social preview. It is the picture shown when someone
shares the repository's link.
