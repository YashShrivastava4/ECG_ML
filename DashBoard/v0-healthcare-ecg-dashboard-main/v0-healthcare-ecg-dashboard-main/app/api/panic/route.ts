import { NextResponse } from "next/server"
import { triggerPanic } from "@/lib/blynk"

export async function POST() {
  try {
    await triggerPanic()
    return NextResponse.json({ ok: true }, { status: 200 })
  } catch (error) {
    const message = error instanceof Error ? error.message : "Failed to trigger panic"
    return NextResponse.json({ ok: false, error: message }, { status: 500 })
  }
}
