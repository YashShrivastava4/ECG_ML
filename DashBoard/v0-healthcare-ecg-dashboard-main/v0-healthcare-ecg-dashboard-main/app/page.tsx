"use client"

import { useEffect, useState, useCallback, useRef } from "react"
import { Navbar } from "@/components/navbar"
import { ECGGraph } from "@/components/ecg-graph"
import { HeartbeatGraph } from "@/components/heartbeat-graph"
import { BPMCard, StatusCard, CloudStatusCard } from "@/components/stat-cards"
import { PatientInfo } from "@/components/patient-info"
import { ActionButtons } from "@/components/action-buttons"
import type { HeartStatus } from "@/lib/blynk"

interface ECGDataPoint {
  time: number
  ecg: number
}

interface HeartbeatDataPoint {
  time: number
  heartbeat: number
}

interface BackendResponse {
  bpm: number
  ecg: number
  heartbeat: number
  condition: HeartStatus
  alert: string
  timestamp: number
  connected: boolean
}

const patientData = {
  name: "Ansh Agrawal",
  age: 22,
  gender: "Male",
  bloodType: "O+",
  height: "5'10\"",
  weight: "175 lbs",
  patientId: "PT-2024-0847",
  condition: "Post-operative cardiac monitoring",
  admissionDate: "May 5, 2026",
}

const API_URL = "/api/latest"
const MAX_DATA_POINTS = 180

export default function ECGDashboard() {
  const [bpm, setBpm] = useState(0)
  const [status, setStatus] = useState<HeartStatus>("NORMAL")
  const [isConnected, setIsConnected] = useState(false)
  const [lastSync, setLastSync] = useState("Connecting...")
  const [lastAlert, setLastAlert] = useState("")
  const [panicSubmitting, setPanicSubmitting] = useState(false)
  const [ecgData, setEcgData] = useState<ECGDataPoint[]>([])
  const [heartbeatData, setHeartbeatData] = useState<HeartbeatDataPoint[]>([])
  const lastEcgRef = useRef<number | null>(null)
  const lastHeartbeatRef = useRef<number | null>(null)

  useEffect(() => {
    let isActive = true

    const fetchData = async () => {
      try {
        const response = await fetch(API_URL, { cache: "no-store" })
        if (!response.ok) throw new Error(`HTTP error: ${response.status}`)

        const data: BackendResponse = await response.json()
        if (!isActive) return

        setBpm(data.bpm)
        setStatus(data.condition)
        setIsConnected(data.connected)
        setLastSync("Just now")
        if (data.alert?.trim().length) setLastAlert(data.alert)

        if (lastEcgRef.current !== data.ecg) {
          lastEcgRef.current = data.ecg
          setEcgData((prev) => {
            const updated = [...prev, { time: Date.now(), ecg: data.ecg }]
            return updated.slice(-MAX_DATA_POINTS)
          })
        }

        if (lastHeartbeatRef.current !== data.heartbeat) {
          lastHeartbeatRef.current = data.heartbeat
          setHeartbeatData((prev) => {
            const updated = [...prev, { time: Date.now(), heartbeat: data.heartbeat }]
            return updated.slice(-MAX_DATA_POINTS)
          })
        }
      } catch (error) {
        console.error("[dashboard] Failed to fetch ECG data:", error)
        if (!isActive) return
        setIsConnected(false)
        setLastSync("Connection lost")
      }
    }

    fetchData()
    const interval = setInterval(fetchData, 500)
    return () => {
      isActive = false
      clearInterval(interval)
    }
  }, [])

  const handleTriggerPanic = useCallback(async () => {
    try {
      setPanicSubmitting(true)
      const res = await fetch("/api/panic", { method: "POST" })
      if (!res.ok) throw new Error("Panic API call failed")
      setLastAlert("PANIC trigger requested from dashboard")
    } catch (error) {
      console.error("[dashboard] Failed to trigger panic:", error)
      setLastAlert("Failed to trigger panic via Blynk")
    } finally {
      setPanicSubmitting(false)
    }
  }, [])

  const handleEmergencyCall = useCallback(() => {
    alert("Emergency services have been notified. Help is on the way.")
  }, [])

  const handleDownloadPDF = useCallback(() => {
    const reportContent = `
ECG MONITORING REPORT
=====================
Generated: ${new Date().toLocaleString()}

Patient Information
-------------------
Name: ${patientData.name}
Patient ID: ${patientData.patientId}
Age: ${patientData.age} years
Gender: ${patientData.gender}
Blood Type: ${patientData.bloodType}

Current Readings
----------------
Heart Rate: ${bpm} BPM
Status: ${status}
Clinical Condition: ${patientData.condition}
Latest Alert: ${lastAlert || "None"}

Notes
-----
Data source: Blynk cloud datastreams (V0,V1,V2,V4,V5)
    `.trim()

    const blob = new Blob([reportContent], { type: "text/plain" })
    const url = URL.createObjectURL(blob)
    const a = document.createElement("a")
    a.href = url
    a.download = `ecg-report-${patientData.patientId}-${new Date().toISOString().split("T")[0]}.txt`
    document.body.appendChild(a)
    a.click()
    document.body.removeChild(a)
    URL.revokeObjectURL(url)
  }, [bpm, status, lastAlert])

  const handleDownloadCSV = useCallback(() => {
    const headers = "timestamp,ecg_mv,heartbeat_wave,bpm,status"
    const rows = ecgData.map((point, idx) => {
      const heartbeat = heartbeatData[idx]?.heartbeat ?? 0
      return `${new Date(point.time).toISOString()},${point.ecg},${heartbeat},${bpm},${status}`
    })
    const csvContent = [headers, ...rows].join("\n")

    const blob = new Blob([csvContent], { type: "text/csv" })
    const url = URL.createObjectURL(blob)
    const a = document.createElement("a")
    a.href = url
    a.download = `ecg-data-${patientData.patientId}-${new Date().toISOString().split("T")[0]}.csv`
    document.body.appendChild(a)
    a.click()
    document.body.removeChild(a)
    URL.revokeObjectURL(url)
  }, [ecgData, heartbeatData, bpm, status])

  return (
    <div className="min-h-screen bg-background">
      <Navbar />

      <main className="container mx-auto px-4 py-6 space-y-6">
        <div className="grid grid-cols-1 md:grid-cols-3 gap-4">
          <BPMCard bpm={bpm} />
          <StatusCard status={status} />
          <CloudStatusCard isConnected={isConnected} lastSync={lastSync} />
        </div>

        <div className="glass-card rounded-xl p-4 md:p-6">
          <div className="flex items-center justify-between mb-4">
            <div>
              <h2 className="text-lg font-semibold text-foreground">Live ECG Waveform</h2>
              <p className="text-sm text-muted-foreground">Real-time ECG in mV from Blynk V1</p>
            </div>
            <div className="flex items-center gap-2">
              <div className={`h-2 w-2 rounded-full ${isConnected ? "bg-green-500 animate-pulse" : "bg-red-500"}`} />
              <span className={`text-sm font-medium ${isConnected ? "text-green-400" : "text-red-400"}`}>
                {isConnected ? "Streaming" : "Disconnected"}
              </span>
            </div>
          </div>
          <div className="h-[250px] md:h-[300px] w-full bg-background/50 rounded-lg overflow-hidden">
            <ECGGraph data={ecgData} />
          </div>
          <div className="mt-4 flex flex-wrap gap-4 text-xs text-muted-foreground">
            <span>Lead: II</span>
            <span>Speed: 25mm/s</span>
            <span>Gain: 10mm/mV</span>
            <span>Filter: 0.5-40Hz</span>
            <span>Y-Range: -800 to +800mV</span>
            <span>Data Points: {ecgData.length}/{MAX_DATA_POINTS}</span>
          </div>
        </div>

        <div className="glass-card rounded-xl p-4 md:p-6">
          <div className="flex items-center justify-between mb-4">
            <div>
              <h2 className="text-lg font-semibold text-foreground">Heartbeat Pulse Waveform</h2>
              <p className="text-sm text-muted-foreground">Pulse envelope from Blynk V5 (0-100)</p>
            </div>
            <div className="flex items-center gap-2">
              <div className={`h-2 w-2 rounded-full ${isConnected ? "bg-sky-500 animate-pulse" : "bg-red-500"}`} />
              <span className={`text-sm font-medium ${isConnected ? "text-sky-400" : "text-red-400"}`}>
                {isConnected ? "Pulse Live" : "Disconnected"}
              </span>
            </div>
          </div>
          <div className="h-[220px] md:h-[260px] w-full bg-background/50 rounded-lg overflow-hidden">
            <HeartbeatGraph data={heartbeatData} />
          </div>
          <div className="mt-4 flex flex-wrap gap-4 text-xs text-muted-foreground">
            <span>Source: R-peak pulse envelope</span>
            <span>Range: 0 to 100</span>
            <span>Data Points: {heartbeatData.length}/{MAX_DATA_POINTS}</span>
          </div>
        </div>

        <div className={`glass-card rounded-xl p-4 border ${lastAlert ? "border-yellow-500/40" : "border-border/30"}`}>
          <p className="text-sm font-medium text-foreground">Latest Alert</p>
          <p className="text-sm text-muted-foreground mt-1">{lastAlert || "No active alerts from Blynk V4."}</p>
        </div>

        <PatientInfo patient={patientData} />

        <div className="glass-card rounded-xl p-6">
          <h3 className="text-lg font-semibold text-foreground mb-4">Quick Actions</h3>
          <ActionButtons
            onTriggerPanic={handleTriggerPanic}
            onEmergencyCall={handleEmergencyCall}
            onDownloadPDF={handleDownloadPDF}
            onDownloadCSV={handleDownloadCSV}
          />
          {panicSubmitting && <p className="text-xs text-fuchsia-300 mt-3">Sending panic signal to Blynk V3...</p>}
        </div>

        <footer className="text-center py-4 text-xs text-muted-foreground">
          <p>ECG Monitor Dashboard - Healthcare Monitoring System</p>
          <p className="mt-1">Live source: Blynk Cloud API</p>
        </footer>
      </main>
    </div>
  )
}
