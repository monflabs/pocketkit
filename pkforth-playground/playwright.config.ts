import { defineConfig } from '@playwright/test'

// The browser tests run on the built page (npm run build), at its published path; with SITE=1,
// on the whole site (npm run site), served as plain files.
const site = !!process.env.SITE
const url = 'http://127.0.0.1:4179/pocketkit/playground/'
const server = site
  ? 'python3 -m http.server 4179 --bind 127.0.0.1 --directory _site'
  : 'npx vite preview --host 127.0.0.1 --port 4179 --strictPort'

export default defineConfig({
  fullyParallel: true,
  workers: 4,
  retries: process.env.CI ? 1 : 0,
  timeout: 60_000,
  expect: { timeout: 15_000 }, // for a busy machine
  testDir: 'tests/browser',
  testIgnore: site ? [] : ['site.spec.ts'],
  use: { baseURL: url },
  projects: [
    { name: 'chrome', use: { channel: 'chrome' } },
    { name: 'firefox', use: { browserName: 'firefox' } },
    { name: 'webkit', use: { browserName: 'webkit' } }, // Safari's engine
  ],
  webServer: { command: server, url },
})
