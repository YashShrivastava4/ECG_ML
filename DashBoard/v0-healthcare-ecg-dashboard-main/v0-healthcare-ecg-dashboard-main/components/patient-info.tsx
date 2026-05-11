"use client"

import { User, Calendar, Droplets, Ruler, Weight, FileText, Stethoscope } from "lucide-react"

interface PatientData {
  name: string
  age: number
  gender: string
  bloodType: string
  height: string
  weight: string
  patientId: string
  condition: string
  admissionDate: string
}

interface PatientInfoProps {
  patient: PatientData
}

export function PatientInfo({ patient }: PatientInfoProps) {
  return (
    <div className="glass-card rounded-xl p-6">
      <div className="flex items-center gap-3 mb-6">
        <div className="h-12 w-12 rounded-full bg-primary/20 flex items-center justify-center">
          <User className="h-6 w-6 text-primary" />
        </div>
        <div>
          <h3 className="text-lg font-semibold text-foreground">{patient.name}</h3>
          <p className="text-sm text-muted-foreground">Patient ID: {patient.patientId}</p>
        </div>
      </div>
      
      <div className="grid grid-cols-2 md:grid-cols-4 gap-4">
        <InfoItem icon={Calendar} label="Age" value={`${patient.age} years`} />
        <InfoItem icon={User} label="Gender" value={patient.gender} />
        <InfoItem icon={Droplets} label="Blood Type" value={patient.bloodType} />
        <InfoItem icon={Ruler} label="Height" value={patient.height} />
        <InfoItem icon={Weight} label="Weight" value={patient.weight} />
        <InfoItem icon={FileText} label="Admission" value={patient.admissionDate} />
        <InfoItem icon={Stethoscope} label="Condition" value={patient.condition} className="col-span-2" />
      </div>
    </div>
  )
}

interface InfoItemProps {
  icon: React.ElementType
  label: string
  value: string
  className?: string
}

function InfoItem({ icon: Icon, label, value, className }: InfoItemProps) {
  return (
    <div className={`flex items-start gap-3 ${className || ''}`}>
      <div className="h-8 w-8 rounded-lg bg-secondary flex items-center justify-center shrink-0">
        <Icon className="h-4 w-4 text-muted-foreground" />
      </div>
      <div>
        <p className="text-xs text-muted-foreground">{label}</p>
        <p className="text-sm font-medium text-foreground">{value}</p>
      </div>
    </div>
  )
}
