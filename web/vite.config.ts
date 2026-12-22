import { defineConfig } from 'vite'

export default defineConfig({
  base: './',
  // The example picker reads ../examples.
  server: { fs: { allow: ['..'] } },
})
