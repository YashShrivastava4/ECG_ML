"use client"

import { LineChart, Line, XAxis, YAxis, ResponsiveContainer, ReferenceLine } from "recharts"

interface HeartbeatDataPoint {
  time: number
  heartbeat: number
}

interface HeartbeatGraphProps {
  data: HeartbeatDataPoint[]
}

export function HeartbeatGraph({ data }: HeartbeatGraphProps) {
  return (
    <div className="w-full h-full relative">
      <div
        className="absolute inset-0 opacity-10"
        style={{
          backgroundImage: `
            linear-gradient(rgba(56, 189, 248, 0.3) 1px, transparent 1px),
            linear-gradient(90deg, rgba(56, 189, 248, 0.3) 1px, transparent 1px)
          `,
          backgroundSize: "20px 20px",
        }}
      />

      <ResponsiveContainer width="100%" height="100%">
        <LineChart data={data} margin={{ top: 10, right: 10, left: 10, bottom: 10 }}>
          <XAxis dataKey="time" hide />
          <YAxis domain={[0, 100]} hide />
          <ReferenceLine y={0} stroke="rgba(56, 189, 248, 0.2)" strokeDasharray="3 3" />
          <Line
            type="monotone"
            dataKey="heartbeat"
            stroke="#38bdf8"
            strokeWidth={2.2}
            dot={false}
            isAnimationActive={false}
            style={{
              filter: "drop-shadow(0 0 6px rgb(56 189 248 / 0.8)) drop-shadow(0 0 12px rgb(56 189 248 / 0.5))",
            }}
          />
        </LineChart>
      </ResponsiveContainer>
    </div>
  )
}
