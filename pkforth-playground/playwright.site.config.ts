// The browser tests on the whole site (npm run test:site): playwright.config.ts with SITE set.
// Set here and not in package.json, as "SITE=1 command" does not run in Windows' shell.
process.env.SITE = '1'

export default (await import('./playwright.config')).default
