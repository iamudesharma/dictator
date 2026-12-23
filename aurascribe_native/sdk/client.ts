// Credentials are supplied by a locally launched AuraNative serve process.
// Keep the token in memory and never follow redirects with a bearer header.
export type Service = { port: number; token: string; model: string }
export type Transcript = { transcript: string; durationMs: number; model: string }

export async function transcribe(
  service: Service, wav: Uint8Array, signal?: AbortSignal,
): Promise<Transcript> {
  if (!Number.isInteger(service.port) || service.port < 1 || service.port > 65535)
    throw new RangeError("Invalid local port")
  const result = await fetch(`http://127.0.0.1:${service.port}/transcriptions`, {
    method: "POST", redirect: "error", signal,
    headers: { "Content-Type": "audio/wav", Authorization: `Bearer ${service.token}` },
    body: new Uint8Array(wav),
  })
  if (!result.ok) throw new Error(`Local transcription failed (${result.status})`)
  return result.json() as Promise<Transcript>
}
