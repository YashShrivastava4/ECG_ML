# v0-healthcare-ecg-dashboard

This is a [Next.js](https://nextjs.org) project bootstrapped with [v0](https://v0.app).

## Built with v0

This repository is linked to a [v0](https://v0.app) project. You can continue developing by visiting the link below -- start new chats to make changes, and v0 will push commits directly to this repo. Every merge to `main` will automatically deploy.

[Continue working on v0 →](https://v0.app/chat/projects/prj_cJYGNYeWDLuXoHaVAfLW4EudoGjO)

## Getting Started

First, run the development server:

```bash
npm run dev
# or
yarn dev
# or
pnpm dev
```

Open [http://localhost:3000](http://localhost:3000) with your browser to see the result.

You can start editing the page by modifying `app/page.tsx`. The page auto-updates as you edit the file.

## Blynk Configuration

Create a `.env.local` file in this dashboard root:

```bash
BLYNK_AUTH_TOKEN=your_device_auth_token
BLYNK_BASE_URL=https://blynk.cloud
```

If your device is in a region-specific Blynk cluster, set `BLYNK_BASE_URL` to the exact cluster URL (for example `https://blr1.blynk.cloud`).

### Virtual Pins used by dashboard API

- `V0`: BPM
- `V1`: ECG waveform (mV)
- `V2`: Condition string
- `V4`: Last alert text
- `V5`: Heartbeat pulse waveform (0-100)

## Learn More

To learn more, take a look at the following resources:

- [Next.js Documentation](https://nextjs.org/docs) - learn about Next.js features and API.
- [Learn Next.js](https://nextjs.org/learn) - an interactive Next.js tutorial.
- [v0 Documentation](https://v0.app/docs) - learn about v0 and how to use it.

<a href="https://v0.app/chat/api/kiro/clone/devexxxx/v0-healthcare-ecg-dashboard" alt="Open in Kiro"><img src="https://pdgvvgmkdvyeydso.public.blob.vercel-storage.com/open%20in%20kiro.svg?sanitize=true" /></a>
