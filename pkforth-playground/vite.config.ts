import tailwindcss from '@tailwindcss/vite'
import react from '@vitejs/plugin-react'
import { defineConfig } from 'vite'

// The page is published next to the documentation: https://monflabs.github.io/pocketkit/playground/
export default defineConfig({
  base: '/pocketkit/playground/',
  plugins: [react(), tailwindcss()],
  resolve: { alias: { '@': `${import.meta.dirname}/src` } },
  appType: 'mpa', // a missing file is a 404, as on the site, not index.html
  build: { chunkSizeWarningLimit: 1200 }, // in KB; about 320 KB compressed
  worker: { format: 'es' },
})
