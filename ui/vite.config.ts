import { defineConfig } from 'vite';
import react from '@vitejs/plugin-react';

// The plugin embeds every file of dist/ by file name, so the build output must be flat:
// no sub-folders, relative URLs, and everything small enough to inline.
export default defineConfig({
  plugins: [react()],
  base: './',
  server: { port: 5173, strictPort: true, host: 'localhost' },
  build: {
    outDir: 'dist',
    emptyOutDir: true,
    cssCodeSplit: false,
    assetsInlineLimit: 100_000_000,
    modulePreload: false,
    rollupOptions: {
      output: {
        entryFileNames: '[name]-[hash].js',
        chunkFileNames: '[name]-[hash].js',
        assetFileNames: '[name]-[hash][extname]',
      },
    },
  },
});
