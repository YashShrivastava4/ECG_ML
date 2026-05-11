"use client"

import { useEffect, useState } from "react"
import { Heart, Activity, Cloud, CloudOff, Wifi, WifiOff } from "lucide-react"
import { cn } from "@/lib/utils"
import type { HeartStatus } from "@/lib/blynk"

interface BPMCardProps {
  bpm: number
}

export function BPMCard({ bpm }: BPMCardProps) {
  const [isBeating, setIsBeating] = useState(false)
  
  useEffect(() => {
    if (bpm <= 0) return

    const interval = setInterval(() => {
      setIsBeating(true)
      setTimeout(() => setIsBeating(false), 150)
    }, (60 / bpm) * 1000)
    
    return () => clearInterval(interval)
  }, [bpm])
  
  return (
    <div className="glass-card rounded-xl p-5 flex flex-col h-full">
      <div className="flex items-center gap-2 mb-3">
        <Heart 
          className={cn(
            "h-5 w-5 text-red-500 transition-transform duration-150",
            isBeating && "scale-125"
          )}
          fill="currentColor"
        />
        <span className="text-sm text-muted-foreground font-medium">Heart Rate</span>
      </div>
      <div className="flex items-baseline gap-2 mt-auto">
        <span className="text-5xl font-bold text-foreground tracking-tight font-mono">{bpm}</span>
        <span className="text-lg text-muted-foreground">BPM</span>
      </div>
      <div className="mt-3 flex items-center gap-2">
        <div className="h-1.5 w-1.5 rounded-full bg-green-500 animate-status-pulse" />
        <span className="text-xs text-muted-foreground">Live monitoring</span>
      </div>
    </div>
  )
}

interface StatusCardProps {
  status: HeartStatus
}

export function StatusCard({ status }: StatusCardProps) {
  const statusConfig = {
    NORMAL: {
      color: "text-green-400",
      bgColor: "bg-green-500/10",
      borderColor: "border-green-500/30",
      icon: Activity,
      description: "Rhythm is stable"
    },
    TACHYCARDIA: {
      color: "text-yellow-400",
      bgColor: "bg-yellow-500/10",
      borderColor: "border-yellow-500/30",
      icon: Activity,
      description: "Elevated heart rate"
    },
    BRADYCARDIA: {
      color: "text-red-400",
      bgColor: "bg-red-500/10",
      borderColor: "border-red-500/30",
      icon: Activity,
      description: "Low heart rate"
    },
    LEAD_OFF: {
      color: "text-orange-400",
      bgColor: "bg-orange-500/10",
      borderColor: "border-orange-500/30",
      icon: Activity,
      description: "Electrode disconnected"
    },
    PANIC: {
      color: "text-fuchsia-400",
      bgColor: "bg-fuchsia-500/10",
      borderColor: "border-fuchsia-500/30",
      icon: Activity,
      description: "Emergency mode active"
    }
  }
  
  const config = statusConfig[status]
  const StatusIcon = config.icon
  
  return (
    <div className="glass-card rounded-xl p-5 flex flex-col h-full">
      <div className="flex items-center gap-2 mb-3">
        <StatusIcon className={cn("h-5 w-5", config.color)} />
        <span className="text-sm text-muted-foreground font-medium">Status</span>
      </div>
      <div className={cn(
        "px-4 py-2 rounded-lg border w-fit mt-auto",
        config.bgColor,
        config.borderColor
      )}>
        <span className={cn("text-xl font-bold tracking-wide", config.color)}>
          {status}
        </span>
      </div>
      <div className="mt-3 flex items-center gap-2">
        <div className={cn(
          "h-1.5 w-1.5 rounded-full animate-status-pulse",
          status === "NORMAL"
            ? "bg-green-500"
            : status === "TACHYCARDIA"
              ? "bg-yellow-500"
              : status === "LEAD_OFF"
                ? "bg-orange-500"
                : status === "PANIC"
                  ? "bg-fuchsia-500"
                  : "bg-red-500"
        )} />
        <span className="text-xs text-muted-foreground">{config.description}</span>
      </div>
    </div>
  )
}

interface CloudStatusCardProps {
  isConnected: boolean
  lastSync?: string
}

export function CloudStatusCard({ isConnected, lastSync }: CloudStatusCardProps) {
  return (
    <div className="glass-card rounded-xl p-5 flex flex-col h-full">
      <div className="flex items-center gap-2 mb-3">
        {isConnected ? (
          <Cloud className="h-5 w-5 text-blue-400" />
        ) : (
          <CloudOff className="h-5 w-5 text-muted-foreground" />
        )}
        <span className="text-sm text-muted-foreground font-medium">Cloud Sync</span>
      </div>
      <div className="flex items-center gap-3 mt-auto">
        {isConnected ? (
          <Wifi className="h-6 w-6 text-green-400" />
        ) : (
          <WifiOff className="h-6 w-6 text-red-400" />
        )}
        <span className={cn(
          "text-xl font-semibold",
          isConnected ? "text-green-400" : "text-red-400"
        )}>
          {isConnected ? "Connected" : "Disconnected"}
        </span>
      </div>
      <div className="mt-3 flex items-center gap-2">
        <div className={cn(
          "h-1.5 w-1.5 rounded-full",
          isConnected ? "bg-green-500 animate-status-pulse" : "bg-red-500"
        )} />
        <span className="text-xs text-muted-foreground">
          {lastSync ? `Last sync: ${lastSync}` : "Syncing data..."}
        </span>
      </div>
    </div>
  )
}
