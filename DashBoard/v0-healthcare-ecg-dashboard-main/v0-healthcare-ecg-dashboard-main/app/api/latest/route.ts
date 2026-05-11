import { NextResponse } from "next/server"
import { getLatestTelemetry } from "@/lib/blynk"

export async function GET() {
  try {
    const data = await getLatestTelemetry()
    return NextResponse.json(data, { status: 200 })
  } catch (error) {
    const message = error instanceof Error ? error.message : "Failed to fetch telemetry"
    return NextResponse.json(
      {
        bpm: 0,
        ecg: 0,
        heartbeat: 0,
        condition: "NORMAL",
        alert: message,
        timestamp: Date.now(),
        connected: false,
      },
      { status: 200 },
    )
  }
}
