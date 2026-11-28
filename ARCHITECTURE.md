# ONIRIQUE AETHER — architecture

Façonneur de ton adaptatif : il analyse le signal en continu, compare son équilibre tonal à une cible, et applique des
corrections dynamiques (coupes et boosts qui changent avec le signal) pour un son plus égal, plus riche, plus abouti.
Inspiré des principes publics d'un « adaptive tone shaper » (cible tonale réglée par quatre contrôles, AMOUNT, zone de
compression fréquentielle au-dessus de 7) ; **moteur entièrement original** : aucun algorithme propriétaire n'est reproduit.

## Chaîne de traitement

```
entrée ─ INPUT ─┬─ 1. Input Analysis ─ 2. Spectral Analysis ─ 3. Adaptive Target ─ 4. Frequency Correction ─┐
                │                                               (cible)              (niveau-indépendant)     │
                │                                                                    5/6. Dynamic + Squash ───┤ gains par bande
                │                                                                    (niveau-dépendant)       │
                └─ filtrage : STFT (NORMAL / HIGH) ou cloches à phase minimale (LOW LATENCY) ◄──────────────────┘
                   └─ 7. Output Stage : WET TRIM ─ MIX (son direct retardé de la latence) ─ DELTA ─ OUTPUT
```

| Module | Fichier | Rôle |
|---|---|---|
| 1. Input Analysis | `dsp/AetherEngine.h` | gain d'entrée, routage stéréo (LINKED, M/S, L/R, mono), loudness court terme (calibrages auto) |
| 2. Spectral Analysis | `dsp/Analysis.h` | FFT (fenêtre de Hann), énergie dans 40 bandes perceptives (20 Hz – 20 kHz, ~1/4 d'octave), enveloppes rapide (ATTACK / RELEASE) et lente (le caractère, ~1,5 s) |
| 3. Adaptive Target Engine | `dsp/Target.h` | la tendance spectrale du signal (pente ajustée en dB/octave, pondérée), + les quatre contrôles de ton (bosses douces en fréquence logarithmique), **recentrés** pour rester neutres en niveau (monter HIGH baisse un peu le reste) |
| 4. Frequency Correction Engine | `dsp/Correction.h` | écart signal ↔ cible normalisé (indépendant du niveau), coupe des accumulations, boost des manques ; gardes : pas de boost dans une bande presque vide, pas de boost des aigus sur une sifflante (crête rapide), pas de grave gonflé, résonances étroites tenues ; lissage en fréquence et dans le temps |
| 5/6. Dynamic Compression + Squash | `dsp/Squash.h` | AMOUNT au-dessus de 7 : compression **descendante** au-dessus d'un seuil et **ascendante** en dessous, bande par bande ; seuils posés sur la cible et suivant une courbe d'égale sonie (plus de compression là où l'oreille est sensible, genou plus doux) ; SQUASH CAL règle la sensibilité |
| Filtrage | `dsp/Stft.h`, `dsp/MinPhaseEq.h` | NORMAL / HIGH : STFT à recouvrement 75 % (fenêtres racine de Hann), gains réels par case (filtre à phase nulle dans la trame, ni pré-écho marqué ni rotation de phase) ; LOW LATENCY : 30 cloches à phase minimale conçues par moindres carrés régularisés, **0 échantillon de latence** |
| 7. Output Stage | `dsp/AetherEngine.h` | WET TRIM, MIX en phase (le son direct passe par la même latence), DELTA (n'entendre que ce qui est enlevé / ajouté), OUTPUT, BYPASS en fondu |

## Modes, latence, qualité

| Mode | Filtrage | Analyse | Latence (48 kHz) |
|---|---|---|---|
| NORMAL | STFT 1024 points (×2 à 88,2/96 kHz, ×4 à 176,4/192 kHz), saut 256 | même FFT | 1024 échantillons (21 ms) |
| HIGH | STFT 2048 points, saut 512 | résolution double (graves plus précis) | 2048 échantillons (43 ms) |
| LOW LATENCY | cloches à phase minimale | FFT 1024 sans anticipation | 0 |

La latence est déclarée au DAW et le son direct (MIX, DELTA, BYPASS) est retardé d'autant : tout reste en phase.
Changer de mode recalcule le moteur sur le fil des messages (audio suspendu le temps du changement).

**Suréchantillonnage** : pas utile ici. Le traitement est une égalisation (gains linéaires lents) : il ne crée pas
d'harmoniques, donc pas de repliement ; le SQUASH agit aussi par gains de bandes lissés, pas par écrêtage. Le sélecteur
QUALITY remplace le suréchantillonnage (la résolution d'analyse est ce qui compte).

## Temps réel

- Aucune allocation, aucun verrou dans le fil audio : tous les tampons sont créés dans `prepare()`.
- Tampons de taille quelconque : les trames STFT sont gérées par file circulaire, indépendamment de la taille de bloc.
- Fréquences d'échantillonnage 44,1 à 192 kHz : la taille de FFT suit le rythme pour garder la même résolution en Hz.
- Interface ↔ moteur : valeurs atomiques (courbes, mètres), jamais de verrou.

## Stéréo

- **LINKED** : analyse sur les deux canaux ensemble, même correction partout (l'image ne bouge pas).
- **M/S** et **L/R** : deux analyses, deux corrections ; **LINK** (0–100 %) rapproche les deux analyses.
- **Mono** : un seul canal.

## Limites et compromis connus

- La STFT limite la finesse dans l'extrême grave (une case = 47 Hz en NORMAL à 48 kHz) : les corrections sous ~80 Hz
  sont larges ; HIGH double la précision.
- LOW LATENCY n'a pas d'anticipation : sur une attaque très brève, la correction arrive après le début de la note
  (comme tout traitement dynamique sans latence).
- Les contrôles de ton ne sont pas des dB d'EQ : ils déplacent la cible ; l'effet réel dépend du signal (c'est voulu).
