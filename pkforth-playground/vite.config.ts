import { defineConfig } from 'vite'

// The page is published next to the documentation: https://monflabs.github.io/pocketkit/playground/
export default defineConfig({
  base: '/pocketkit/playground/',
  worker: { format: 'es' },
})
