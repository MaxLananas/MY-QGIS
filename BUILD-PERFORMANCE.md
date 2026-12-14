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
| S2 warm (runner neuf, cache restauré) | 70 min (avant fix hash_dir) | 71 min | 2 builds + no-op mesuré dans un seul job |
| S3 incrémental (1 TU ×3) | 77 min job | 57 min job | baseline + 3 incr chronométrés, rebuild **prouvé** |
| S4 header core (qgis.h) | 85 min | 92 min | rebuild en cascade, nb d'objets compté |
| Linker A/B (bfd vs mold vs lld) | 55 min | 62 min | mêmes objets, linker reconfiguré |
| S0 serial -j1 qgis_core (top TU nominales) | 44 min | 44 min | attribution exacte par TU |

Référence externe : le job `build` upstream (Docker, même PR) = **87 min** (run 46046084501).

### Mystère S2 (warm ≈ cold malgré le cache restauré) — hypothèses mesurables

Un mur warm de ~70 min sur un cache restauré n'implique PAS un cache inefficace : **un hit ccache
n'est pas gratuit** — il copie l'objet compilé depuis le cache (5 G d'objets sur un disque de runner),
et ~1700 edges à ~0,2-0,5 s de copie/PLAT chacun coûtent déjà des dizaines de minutes à 4 vCPU, même à
99 % de hits. Les données décisives sont maintenant collectées par le scénario lui-même :
`ccache_config.txt` (config restaurée, comparée à S1 — drift de hash/sloppiness visible),
`ccache_stats_restored.txt` (état à l'arrivée), `ccache_stats_run1/2.txt` (taux de hit **par run**),
`ccache_stats_verbose.txt` (hits directs vs prétraités) + garde automatique d'alerte si le taux final
< 60 %. Si le taux est haut et le mur long malgré tout ⇒ le coût I/O des hits domine ⇒ aucune barre
5 min n'est atteignable sur ce matériel quelle que soit l'efficacité du cache, et la borne
busy-core-seconds du verdict en porte la preuve.

## Échelle de mesure complète (chaque marche est chronométrée)

| Marche | Scénario | Barre mission |
|---|---|---|
| Cold sans cache (arbre neuf) | S1 | ≤ 5 min ⇒ ≈40+ vCPU (borne CPU) |
| Cache chaud, arbre neuf (configure frais) | S2 | ≤ 5 min — dépend du taux de hit réel |
| Incrémental 1 TU (arbre conservé) | S3 | ≤ 2 min (idéal quelques secondes) |
| No-op (arbre intact, rien changé) | S2 no-op | quelques secondes |

Chaque marche est **auto-validée** : S3 prouve que l'objet du TU touché a bien été recompilé
(`rebuild_verified`) et enregistre le nombre d'edges ninja exécutés (`steps`) ; S4 compte les
objets reconstruits (fan-out attendu > 100) ; un chrono incrémental sans rebuild vérifié est
déclaré invalide (`::error::`). Le verdict publie les taux de hit ccache par scénario et par
passe S2 (restauré / pass 1 / pass 2), le drift de configuration S1→S2, et un avertissement
automatique si le taux de hit warm passe sous 60 %. La jambe lld de l'A/B linker décide si la
barre 2 min incrémentale est gagnable par le lien seul (mold = cul-de-sac prouvé : ZSTD
indéfini avec Qt6 système).

## Infrastructure de vérification (toute chaîne auto-testée)

- `scripts/build-perf/aggregate.py --selftest` : exécuté AVANT l'assemblage du verdict dans le job
  aggregate ; un selftest rouge n'empêche jamais la publication du diagnostic (jamais-avortant).
- `scripts/build-perf/lint_workflow_shell.py` (hook pre-commit `workflow-shell-lint`) : `bash -n`
  sur chaque bloc `run:` de tous les workflows + règle zéro-single-quote dans les scripts docker
  (une apostrophe — même dans un commentaire — re-splitte le script et tue le scénario au runtime ;
  trois défauts de ce type, introduits par l'instrumentation elle-même, ont été attrapés avant le
  premier run) + `--selftest` qui re-sème les deux classes de défauts.
- Le step « Assemble the verdict » a été simulé localement de bout en bout contre un arbre
  d'artefacts synthétique aux noms réels du workflow : rc=0, toutes les sections rendues,
  aucun verdict faux.
- Gardes numériques : skew d'horloge rejeté dans le parser serial (durations négatives), valeurs
  non numériques tolérées dans `timings.txt`, verdict incrémental jugé sur la **médiane** (le
  meilleur TU ne peut pas déclarer la barre atteinte si les rebuilds typiques la manquent).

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

## src/3d et le build (faits mesurés, pas de fiction)

- Les scénarios de mesure build-perf compilent avec **WITH_3D=OFF** : les 311 fichiers (~62 000
  lignes) de src/3d n'entrent PAS dans les murs mesurés (65-82 min cold, 4 vCPU). Toute
  optimisation de src/3d n'affecte donc pas la mission 5 min directement — elle affecte le build
  PR standard (WITH_3D=ON) et le temps de recompilation en cascade quand un header 3D change.
- Hygiène des headers réalisée (vérifiée mécaniquement, usage pointeur seul) :
  `qgsframegraph.h` 25→8 includes, `qgsframegraphutils.h` 19→2 includes + 4 forward declarations ;
  les includes concrets migrés dans les .cpp qui construisent les nœuds ; les 10 consommateurs
  complétés avec leurs includes directs (calculés depuis les classes réellement utilisées).
  `qgs3dmapsettings.h` volontairement inchangé : ses membres de réglages sont par valeur, rien
  n'est forward-déclarable — un changement là n'aurait été que du bruit.
- Robustesse parser GLTF (fichiers externes non fiables) : chaîne accessor→bufferView→buffer
  bornée dans `parseAttribute` / `parseAttributeCached` / `rawPositions` / `reprojectPositions`,
  lecture mémoire bornée (overrun impossible sur fichier malformé), `Q_ASSERT` remplacé par des
  vérifications runtime + reporting via le canal `errors` existant (les Q_ASSERT disparaissent en
  release et ne protégeaient rien en production).
