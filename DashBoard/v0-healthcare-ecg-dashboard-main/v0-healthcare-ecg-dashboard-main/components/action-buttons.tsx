"use client"

import { Phone, FileText, Download, AlertTriangle, Siren } from "lucide-react"
import { Button } from "@/components/ui/button"
import { cn } from "@/lib/utils"

interface ActionButtonsProps {
  onTriggerPanic: () => void
  onEmergencyCall: () => void
  onDownloadPDF: () => void
  onDownloadCSV: () => void
}

export function ActionButtons({ onTriggerPanic, onEmergencyCall, onDownloadPDF, onDownloadCSV }: ActionButtonsProps) {
  return (
    <div className="flex flex-wrap gap-3">
      <Button
        onClick={onTriggerPanic}
        className={cn(
          "bg-fuchsia-600 hover:bg-fuchsia-700 text-white font-semibold",
          "flex items-center gap-2 px-6 py-5",
          "shadow-lg shadow-fuchsia-600/20 hover:shadow-fuchsia-600/30",
          "transition-all duration-200"
        )}
      >
        <Siren className="h-5 w-5" />
        <span>Trigger Panic Alert</span>
      </Button>

      <Button
        onClick={onEmergencyCall}
        className={cn(
          "bg-red-600 hover:bg-red-700 text-white font-semibold",
          "flex items-center gap-2 px-6 py-5",
          "shadow-lg shadow-red-600/20 hover:shadow-red-600/30",
          "transition-all duration-200"
        )}
      >
        <Phone className="h-5 w-5" />
        <span>Emergency Call</span>
        <AlertTriangle className="h-4 w-4 ml-1 animate-pulse" />
      </Button>
      
      <Button
        onClick={onDownloadPDF}
        variant="secondary"
        className={cn(
          "flex items-center gap-2 px-6 py-5",
          "bg-secondary/80 hover:bg-secondary",
          "border border-border/50",
          "transition-all duration-200"
        )}
      >
        <FileText className="h-5 w-5 text-primary" />
        <span>Download PDF Report</span>
      </Button>
      
      <Button
        onClick={onDownloadCSV}
        variant="secondary"
        className={cn(
          "flex items-center gap-2 px-6 py-5",
          "bg-secondary/80 hover:bg-secondary",
          "border border-border/50",
          "transition-all duration-200"
        )}
      >
        <Download className="h-5 w-5 text-primary" />
        <span>Download CSV Data</span>
      </Button>
    </div>
  )
}
