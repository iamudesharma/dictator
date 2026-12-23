const { spawn } = require("node:child_process")
const { readFileSync } = require("node:fs")
const { once } = require("node:events")
const { transcribe } = require("../build/sdk/client.js")

async function test() {
  const audio = readFileSync("../.aurascribe/benchmarks/memory/fixture.wav")
  const server = spawn("build/AuraScribe Native.app/Contents/MacOS/AuraNative", ["serve", "parakeet_v3"])
  try {
    const [line] = await Promise.race([
      once(server.stdout, "data"),
      once(server, "exit").then(() => { throw new Error("API exited") })
    ])
    const info = JSON.parse(line)
    const result = await transcribe(info, audio, AbortSignal.timeout(60000))
    if (result.durationMs !== 6625 || result.transcript.length !== 105) throw new Error("Unexpected output")
    console.log("TypeScript client and local server matched fixture duration and text length")
  } finally {
    server.kill()
  }
}
test().catch(e => { console.error(e.message); process.exitCode = 1 })
