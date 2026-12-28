import { defineConfig } from '@playwright/test'

// The browser tests run on the built page (npm run build), at its published path.
const url = 'http://127.0.0.1:4179/pocketkit/playground/'

export default defineConfig({
  fullyParallel: true,
  workers: 4,
  testDir: 'tests/browser',
  use: { baseURL: url },
  projects: [
    { name: 'chrome', use: { channel: 'chrome' } },
    { name: 'firefox', use: { browserName: 'firefox' } },
    { name: 'webkit', use: { browserName: 'webkit' } }, // Safari's engine
  ],
  webServer: { command: 'npx vite preview --host 127.0.0.1 --port 4179 --strictPort', url },
})
