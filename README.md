# ONIRIQUE AETHER (JUCE 8 / VST3, AU)

Façonneur de ton adaptatif pour la voix : 40 bandes en STFT, une cible tonale qui suit la forme naturelle du son,
AMOUNT (correction, poli, SQUASH et densité au-dessus de 7), quatre contrôles de ton LOW / LOW MID / HIGH MID / HIGH,
DELTA, M/S et L/R, trois qualités (NORMAL, HIGH, LOW LATENCY sans latence). Le détail du moteur est dans ARCHITECTURE.md.

Banc : `AetherBench` (neutre, BYPASS exact, accumulation tenue, tons, sifflantes, dynamique gardée, reprise après
pause, valeurs invalides, charge). `AetherBench render voix.wav life|pause|dossier …` mesure une vraie prise.
Chaque envoi sur `main` compile Mac et Windows, passe le banc et publie dans ONIRIQUE CENTRAL.
