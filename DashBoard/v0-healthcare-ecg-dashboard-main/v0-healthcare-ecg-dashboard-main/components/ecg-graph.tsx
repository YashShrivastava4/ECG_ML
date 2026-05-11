"use client"

import { LineChart, Line, XAxis, YAxis, ResponsiveContainer, ReferenceLine } from "recharts"

interface ECGDataPoint {
  time: number
  ecg: number
}

interface ECGGraphProps {
  data: ECGDataPoint[]
}

export function ECGGraph({ data }: ECGGraphProps) {
  return (
    <div className="w-full h-full relative">
      {/* Grid overlay */}
      <div 
        className="absolute inset-0 opacity-10"
        style={{
          backgroundImage: `
            linear-gradient(rgba(74, 222, 128, 0.3) 1px, transparent 1px),
            linear-gradient(90deg, rgba(74, 222, 128, 0.3) 1px, transparent 1px)
          `,
          backgroundSize: '20px 20px'
        }}
      />
      
      <ResponsiveContainer width="100%" height="100%">
        <LineChart data={data} margin={{ top: 10, right: 10, left: 10, bottom: 10 }}>
          <XAxis dataKey="time" hide />
          <YAxis domain={[-800, 800]} hide />
          <ReferenceLine y={0} stroke="rgba(74, 222, 128, 0.2)" strokeDasharray="3 3" />
          <Line
            type="monotone"
            dataKey="ecg"
            stroke="#4ade80"
            strokeWidth={2.5}
            dot={false}
            isAnimationActive={false}
            style={{
              filter: 'drop-shadow(0 0 6px rgb(74 222 128 / 0.8)) drop-shadow(0 0 12px rgb(74 222 128 / 0.5))'
            }}
          />
        </LineChart>
      </ResponsiveContainer>
      
      {/* Live indicator pulse */}
      <div 
        className="absolute top-2 right-2 flex items-center gap-2"
      >
        <div className="h-2 w-2 rounded-full bg-green-500 animate-pulse" />
      </div>
    </div>
  )
}
