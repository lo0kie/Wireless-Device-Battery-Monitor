// Folds Vite's JS/CSS output into a single HTML document that can be embedded as an RCDATA
// resource and passed to WebView2.NavigateToString (which cannot resolve relative URLs).
import { readFile, writeFile } from "node:fs/promises";
import { fileURLToPath } from "node:url";
import path from "node:path";

const root = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const dist = path.join(root, "dist");
const target = path.resolve(root, "../res/settings.html");

let html = await readFile(path.join(dist, "index.html"), "utf8");
const js = await readFile(path.join(dist, "panel.js"), "utf8");
let css = "";
try {
  css = await readFile(path.join(dist, "panel.css"), "utf8");
} catch {
  // Tailwind emits no stylesheet only when the app has no styles at all.
}

const scriptTag = /<script\b[^>]*\bsrc="[^"]*panel\.js"[^>]*><\/script>/u;
const cssTag = /<link\b[^>]*\brel="stylesheet"[^>]*>/u;

if (!scriptTag.test(html)) throw new Error("Vite output has no panel.js script tag");
// A replacement function is required: minified JS contains "$&" sequences which a plain
// replacement string would expand into the matched script tag.
// Vite emits a single chunk with no import/export, so a classic script avoids module-origin
// restrictions in NavigateToString. Inline scripts are not deferred, hence it is moved to the end
// of <body> so #app already exists when Vue mounts.
const inlineScript = () => `<script>\n${js.replaceAll("</script>", "<\\/script>")}\n</script>`;
html = html.replace(scriptTag, "").replace("</body>", () => `${inlineScript()}\n</body>`);
if (css) {
  html = cssTag.test(html)
    ? html.replace(cssTag, () => `<style>\n${css}\n</style>`)
    : html.replace("</head>", () => `<style>\n${css}\n</style>\n</head>`);
}

if (!html.includes("__BOOT_JSON__")) throw new Error("Boot placeholder was lost during the build");
await writeFile(target, html, "utf8");
console.log(`Wrote ${path.relative(root, target)} (${(Buffer.byteLength(html) / 1024).toFixed(0)} KiB)`);
