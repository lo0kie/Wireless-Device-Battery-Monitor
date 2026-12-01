import { defineConfig } from "vite";
import vue from "@vitejs/plugin-vue";
import tailwindcss from "@tailwindcss/vite";

// The panel is embedded in the exe as a single RCDATA string and loaded with
// NavigateToString, so the build must produce one self-contained index.html.
// scripts/inline-web.mjs folds the emitted JS/CSS into that document afterwards.
export default defineConfig({
  plugins: [vue(), tailwindcss()],
  build: {
    target: "chrome110",
    cssCodeSplit: false,
    assetsInlineLimit: Number.POSITIVE_INFINITY,
    rollupOptions: {
      output: {
        entryFileNames: "panel.js",
        chunkFileNames: "panel.[name].js",
        assetFileNames: "panel.[ext]",
      },
    },
  },
});
