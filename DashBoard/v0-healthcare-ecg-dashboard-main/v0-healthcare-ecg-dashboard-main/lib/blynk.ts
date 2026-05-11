export type HeartStatus = "NORMAL" | "TACHYCARDIA" | "BRADYCARDIA" | "LEAD_OFF" | "PANIC"

export interface LatestTelemetry {
  bpm: number
  ecg: number
  heartbeat: number
  condition: HeartStatus
  alert: string
  timestamp: number
  connected: boolean
}

const DEFAULT_BLYNK_BASE_URL = "https://blynk.cloud"

function parseNumber(value: unknown, fallback = 0): number {
  if (typeof value === "number" && Number.isFinite(value)) return value
  if (typeof value === "string") {
    const parsed = Number(value)
    if (Number.isFinite(parsed)) return parsed
  }
  return fallback
}

function parseString(value: unknown, fallback = ""): string {
  if (typeof value === "string") return value
  if (typeof value === "number") return String(value)
  if (Array.isArray(value)) return value.map((v) => String(v)).join(", ")
  return fallback
}

function normalizeCondition(rawCondition: string, bpm: number): HeartStatus {
  const c = rawCondition.trim().toUpperCase()
  if (c.includes("PANIC")) return "PANIC"
  if (c.includes("LEAD")) return "LEAD_OFF"
  if (c.includes("TACHY")) return "TACHYCARDIA"
  if (c.includes("BRADY")) return "BRADYCARDIA"
  if (bpm >= 100) return "TACHYCARDIA"
  if (bpm > 0 && bpm < 60) return "BRADYCARDIA"
  return "NORMAL"
}

function synthHeartbeatWave(bpm: number, nowMs: number): number {
  if (bpm <= 0) return 0
  const period = Math.max(300, 60000 / bpm)
  const phase = (nowMs % period) / period

  if (phase < 0.05) return Math.round((phase / 0.05) * 100)
  if (phase < 0.2) return Math.round((1 - (phase - 0.05) / 0.15) * 100)
  return 0
}

function getBlynkConfig() {
  const baseUrl = (process.env.BLYNK_BASE_URL || DEFAULT_BLYNK_BASE_URL).replace(/\/+$/, "")
  const token = process.env.BLYNK_AUTH_TOKEN
  return { baseUrl, token }
}

async function fetchJson(url: string): Promise<unknown> {
  const response = await fetch(url, { cache: "no-store" })
  if (!response.ok) {
    const errorText = await response.text()
    throw new Error(`Blynk API ${response.status}: ${errorText}`)
  }
  return response.json()
}

export async function getLatestTelemetry(): Promise<LatestTelemetry> {
  const { baseUrl, token } = getBlynkConfig()
  if (!token) {
    throw new Error("BLYNK_AUTH_TOKEN is not configured")
  }

  const valuesUrl = `${baseUrl}/external/api/get?token=${encodeURIComponent(token)}&v0&v1&v2&v4&v5`
  const connectedUrl = `${baseUrl}/external/api/isHardwareConnected?token=${encodeURIComponent(token)}`

  const [valuesRaw, connectedRaw] = await Promise.all([fetchJson(valuesUrl), fetchJson(connectedUrl)])
  const values = (valuesRaw as Record<string, unknown>) || {}

  const bpm = Math.max(0, Math.round(parseNumber(values.v0)))
  const ecg = parseNumber(values.v1)
  const nowTs = Date.now()
  const heartbeatRaw = parseNumber(values.v5, Number.NaN)
  const heartbeat = Number.isFinite(heartbeatRaw) ? Math.max(0, Math.min(100, Math.round(heartbeatRaw))) : synthHeartbeatWave(bpm, nowTs)
  const rawCondition = parseString(values.v2, "Normal")
  const alert = parseString(values.v4, "")
  const connected = connectedRaw === true || connectedRaw === "true"

  return {
    bpm,
    ecg,
    heartbeat,
    condition: normalizeCondition(rawCondition, bpm),
    alert,
    timestamp: nowTs,
    connected,
  }
}

export async function triggerPanic(): Promise<void> {
  const { baseUrl, token } = getBlynkConfig()
  if (!token) {
    throw new Error("BLYNK_AUTH_TOKEN is not configured")
  }

  const updateUrl = `${baseUrl}/external/api/update?token=${encodeURIComponent(token)}&v3=1`
  const response = await fetch(updateUrl, { cache: "no-store" })
  if (!response.ok) {
    const errorText = await response.text()
    throw new Error(`Blynk panic update failed (${response.status}): ${errorText}`)
  }
}
