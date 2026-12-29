# SiteForge AI / PitchForge AI

**Live:** https://bits-beyond-ctrl.github.io/siteforge/

Generate a custom website for any local business in 30 seconds, send a pitch link on WhatsApp, let the client make 3 free AI edits, and sell the unlock (₹5,000 + ₹499/mo done-for-you, or $29 source ZIP).

## What's inside
- **Landing** — prompt bar, niche chips, live showcase, pricing
- **Studio** — intake form, sandboxed live preview, desktop/tablet/mobile toggles, watermark, AI refinement chat
- **Lead Hunter** — CSV import, manual leads, Google Places search (BYOK), no-website / social-only flags, lead score, batch generate
- **Outreach Hub** — WhatsApp (`wa.me`) + cold email pitch generator, pitch-link copy, view counts
- **Client Preview** (`#/preview/<id>`) — full-screen site, floating claim bar, 3 free AI edits, view tracking
- **Checkout** — Demo Mode unlock flow (no fake charges); Stripe/Razorpay architecture in `docs/ARCHITECTURE.md`
- **Export** — clean ZIP (`index.html` + hosting README), copy HTML
- **Dashboard / Admin KPIs** — projects, statuses, funnel, revenue

## AI (BYOK only)
No key is bundled. Paste your own Google Gemini or OpenAI-compatible key in the Studio — it stays in your browser. Without a key, the built-in niche engine (gym, cafe, salon, coaching, clinic, real estate, SaaS) + chat commands work fully free.

## Run locally
Open `index.html` in a browser, or `npx serve .`

## Production path
`schema.sql` (Supabase), `.env.example`, `docs/ARCHITECTURE.md` (Next.js App Router migration, API routes, payment webhooks), `docs/NICHE-PRESETS.md` (5 niche packs + pitch templates).

Honest limits: this deploy is a static single-file app — data is browser-local (localStorage), pitch links resolve on the device that created them until Supabase is wired, and live payments need Stripe/Razorpay keys.
