# Présentation synthétique — Projet de fin de semestre

---

## 1) Overview & Objectif (30s)
- Vision: assistant de traduction contextuel
- But: fournir traductions contextuelles et mémoire vocabulaire
- Démo rapide: `Hello world` → `Bonjour monde` (mode demo local)

---

## 2) Environnement & Architecture (90s)
- Type: Desktop / CLI (backend C) + optional web wrapper (Node/Express)
- Séparation: Frontend (CLI or web wrapper) ↔ Backend C (`src/`) ↔ IA API (`src/api_client.c`) ↔ SQLite (`src/storage.c`)
- Diagramme: voir `docs/architecture.md`

---

## 3) Stack Technique & IA (90s)
- Backend: C11, modules: `translator`, `api_client`, `storage` (pointeurs, structures, enums)
- IA: OpenAI/Gemini/HuggingFace; HTTP via `curl` (spawn/popen), JSON parsing via `cJSON` (`src/api_client.c`)
- Frontend & DB: CLI (C) by default. DB: SQLite local. Migration possible to Supabase/Postgres or MongoDB (docs/deployment.md)

---

## 4) Pipeline & Déploiement (60s)
- Dev → Build (`make` / MinGW) → Tests (`bin/test.exe`) → Deploy options: Vercel (wrapper), Docker→Heroku/Railway
- Local justification: démos sans clé API / limites de quota

---

## 5) Démo (2 min)
- Start: build, run web wrapper or CLI in demo mode
  - CLI: `$env:TRANSLATION_API_MODE='demo'; bin\app.exe` or `bin\app.exe --translate "Hello world" "francais" --force-demo`
  - Web: `cd web && npm install && node server.js` → open `http://localhost:3000`
- Show local dictionary effect (`hello -> bonjour`) and history saved in SQLite

---

## 6) Limitations & Prochaines étapes (30s)
- Pas de déploiement public dans le dépôt actuel (option Docker/Heroku documentée)
- Priorités: frontend complet, remote DB, CI, vidéo démonstrative

---

## 7) Mapping évaluation (15s)
- Fonctionnalité & Intégration IA: OK
- Tests & Qualité: OK (unit tests present)
- Déploiement: docs ready; need live URL

---

Contact: Prof. Chafik Boulealam — soutenance: 30 mai 2026
