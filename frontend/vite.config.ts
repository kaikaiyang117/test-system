import { defineConfig } from 'vite'
import vue from '@vitejs/plugin-vue'
import electron from 'vite-plugin-electron/simple'
import { resolve } from 'path'

// Fix: ELECTRON_RUN_AS_NODE must be completely deleted, not just set to empty.
// Electron checks for the existence of this env var to decide whether to run
// in Node.js mode; even an empty string triggers Node mode, skipping browser init.
delete process.env.ELECTRON_RUN_AS_NODE

export default defineConfig({
  plugins: [
    vue(),
    electron({
      main: {
        entry: 'electron/main.ts',
        onstart({ startup }) {
          if (process.platform === 'linux') {
            startup(['.', '--no-sandbox'])
          } else {
            startup()
          }
        },
      },
      preload: {
        input: 'electron/preload.ts',
      },
      renderer: {},
    }),
  ],
  resolve: {
    alias: {
      '@': resolve(__dirname, 'src')
    }
  }
})
