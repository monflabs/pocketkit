import tailwindcss from '@tailwindcss/vite'
import react from '@vitejs/plugin-react'
import { readFileSync } from 'node:fs'
import { defineConfig } from 'vite'

const version = /PKFORTH_VERSION "([^"]+)"/.exec(readFileSync(`${import.meta.dirname}/../pkforth/src/version.h`, 'utf8'))![1]

// The page is published next to the documentation: https://monflabs.github.io/pocketkit/playground/
export default defineConfig({
  base: '/pocketkit/playground/',
  plugins: [react(), tailwindcss()],
  resolve: { alias: { '@': `${import.meta.dirname}/src` } },
  appType: 'mpa', // a missing file is a 404, as on the site, not index.html
  define: { __PKFORTH_VERSION__: JSON.stringify(version) },
  build: {
    chunkSizeWarningLimit: 1200, // in KB; about 320 KB compressed
    license: { fileName: 'licenses/packages.txt' },
  },
  worker: { format: 'es' },
})
