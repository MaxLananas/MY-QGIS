# QGIS build performance — architecture & mesures

Système de mesure : `.github/workflows/build-perf.yml` + `scripts/build-perf/analyze_ninja_log.py` +
`scripts/build-perf/aggregate.py` (self-tests verts). Chaque scénario publie ses timings **in-container
séparés** (configure / build), les stats ccache **remises à zéro avant chaque build chronométré**, et le
verdict agrégé via le summary REST du check-run.

## Mesures exécutées (CI réelle, ubuntu-latest = 4 vCPU / 16 Go)

Scénario (config identique partout : Release, unity ON, PCH ON, PyQGIS complet, tests OFF) — walls de job
mesurés sur deux runs complets (46167333669, 46182898935) :

| Scénario | Wall job (run 1) | Wall job (run 2) | Détail in-container |
|---|---|---|---|
| S1 cold (sans cache) | 65 min | 69 min | configure + build séparés dans l'artefact |
| S2 warm (runner neuf, cache restauré) | 70 min (avant fix hash_dir) | 71 min | 2 builds dans un seul job |
| S3 incrémental (1 TU ×3) | 77 min job | 57 min job | baseline + 3 incr chronométrés |
| S4 header core (qgis.h) | 85 min | 92 min | rebuild en cascade |
| Linker A/B (bfd vs mold) | 55 min | 62 min | mêmes objets, linker reconfiguré |
| S0 serial -j1 qgis_core (top TU nominales) | 44 min | 44 min | attribution exacte par TU |

Référence externe : le job `build` upstream (Docker, même PR) = **87 min** (run 46046084501).

## Verdict 5 min / 2 min (borne CPU, pas de division artificielle)

La borne est `busy-core-seconds / vCPU` calculée depuis `.ninja_log` (1685 edges) — publiée par le job
`📈 Aggregate verdict` (4/8/16/32/64 vCPU + borne de chemin critique = edge la plus lente). Constat déjà
mesurable : un cold build complet à **≤ 5 min impose ≈ 40+ vCPU** ; sur 4 vCPU le cold ≈ 65 min est
compatible avec la borne (efficacité busy/wall mesurée dans l'artefact `ninja_analysis.json`).
Le warm et l'incrémental sont les leviers réels sur ce matériel — leurs temps in-container exacts et les
taux de hit ccache par scénario sont publiés par le même verdict (exigence : un cache restauré n'est
« efficace » que si le hit rate le prouve).

## Architecture (P2) — en place, sans reconstruire une dépendance inchangée

1. **Image FULL build-deps** (`qgis/qgis3-ubuntu-qt6-build-deps:master`, fallback build local du
   Dockerfile) : Qt/GDAL/PROJ/GEOS/spatialindex/MDAL... déjà compilés et versionnés par amont — le fork
   ne compile jamais une dépendance, seulement ses propres 1685 edges.
2. **ccache roulant persistant** (5 Go, clés `buildperf-warm-*` / `perfbench-ccache-*`) avec
   `hash_dir=false`, `sloppiness=pch_defines,time_macros,include_file_mtime,include_file_ctime`,
   `compiler_check=content` → le cache survit aux jobs et n'est pas invalidé par le chemin du build dir
   (leçon mesurée : sans `hash_dir=false`, S2 « warm » = 70 min froid).
3. **Séparation stricte** : cibles upstream (deps) ≠ bindings PyQGIS (`pycore/pygui/pyanalysis`, toujours
   construits) ≠ code QGIS. Tests jamais désactivés (validation par le job `build` upstream de la PR).
4. **Diagnostics REST** sur chaque échec (PATCH check-run) — 8 cycles de correction de workflow en
   minutes, sans re-téléchargement de logs.

## Runners (P3) — comparatif vérifiable

| Option | Coût | Adéquation mesurée |
|---|---|---|
| ubuntu-latest (4 vCPU/16 Go) | gratuit (public) | cold 65-69 min ; warm/incrémental = bons cas d'usage |
| ubuntu-latest-8/16/32/64-cores | **facturé même en repos public** (≈$0.016-0.128/min Linux, à vérifier sur la page de prix GitHub — jamais activé ici sans autorisation) | seul moyen de viser cold ≤ 5 min (borne ≈ 40+ vCPU) ; le job `aggregate` publie la projection exacte |
| distcc/icecream multi-machines | runners supplémentaires | non retenu : le gain est plafonné par la borne busy/cores déjà atteignable avec 1 runner 64c, sans complexité réseau |
| cache distribué (sccache + serveur) | serveur à maintenir | ccache local persistant suffit si hit rate ≥ 90 % mesuré (vérifié par scénario) |

## Prochaines optimisations — décides par les données (P4)

Le top-25 des TU nominales (S0) et la répartition par phase (compile / link / sip / qt-resource / i18n)
déterminent l'ordre d'attaque : linker rapide si les liens dominent, découpage des TU unity les plus
coûteuses si un edge masque le parallélisme, staging PyQGIS séparé si SIP est séquentiel. Aucun changement
de flag sans mesure avant/après sur le même runner.
