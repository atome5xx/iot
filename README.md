# 📝 TP bonus

## 1 Contexte et objectif

Ce projet vise à **mesurer la posture d’un utilisateur en temps réel** grâce à 5 capteurs **MPU-6050** fixés sur différentes zones du dos :

- cervical  
- haut du dos  
- lombaire  
- épaule gauche  
- épaule droite  

Nous récupérons également la temperature du premier capture et la notion "up" pour dire que nous envoyons bien de la donnée.

Les données sont envoyées vers un serveur **Node.js** (`bridge.js`), qui les stocke dans une **base de données Time-Series (PostgreSQL / TimescaleDB)** pour traitement, agrégation et rétention automatique.  

**Objectifs pédagogiques :**

- Utiliser un microcontrôleur ESP32 pour récupérer et transmettre des données de capteurs.  
- Stocker les données de manière temporelle et optimisée.  
- Implémenter agrégation et suppression automatique des données.  
- Préparer une architecture Dockerisée pour simplicité et portabilité.  

---

## 2 Architecture du système
   ┌───────────────┐
   │   ESP32 / Wokwi│
   │ 5 × MPU-6050  │
   │Temperature + Status
   └───────┬───────┘
           │ HTTP POST
           ▼
   ┌───────────────┐
   │ bridge.js     │
   │ Node.js       │
   │ Normalisation │
   │ + Insertion   │
   └───────┬───────┘
           │
           ▼
   ┌───────────────┐
   │ PostgreSQL    │
   │ TimescaleDB   │
   │ Hypertables   │
   │ Aggregation   │
   │ Retention     │
   └───────────────┘


**Flux des données :**

1. L’ESP32 lit les capteurs toutes les 500 ms et envoie un **POST HTTP** à `bridge.js`.
On vient le mettre en parralele en deepsleep pour réduire la consomation de donnée et on le 
réactive toutes les 10sec.  
2. `bridge.js` normalise les données et les stocke dans PostgreSQL :  
   - `posture_raw` → capteurs  
   - `temperature_raw` → température  
   - `status_log` → état du microcontrôleur  
3. TimescaleDB gère :  
   - **Hypertable** pour chaque type de données.  
   - **Agrégation continue toutes les 5 min** (`posture_5min`).  
   - **Rétention automatique de 10 minutes** pour limiter le volume.  

---

## 3 Technologies utilisées

| Composant           | Technologie / Lib |
|--------------------|-----------------|
| Microcontrôleur     | ESP32 (Wokwi)   |
| Capteurs            | MPU-6050        |
| Bridge / Normalisation | Node.js (`bridge.js`) |
| Base de données     | PostgreSQL + TimescaleDB |
| Containerisation    | Docker & Docker Compose |
| Tunnel Wokwi cloud  | Cloudflare Tunnel |
| Dépendances Node.js | `pg`, `ws` |

---

## 4 Déploiement


```bash
npx cloudflared tunnel --url http://localhost:8081
(puis coller l'url dans le script wokwi)

docker compose up -d

node bridge.js


## 5 lien wokwi

Le code foncionne seulement sur nivagateur web, utiliser ce projet wokwi : 
https://wokwi.com/projects/457378780337940481