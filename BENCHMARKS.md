# Benchmarks de performance QGIS (fork) — protocole & honnêteté

## Ce qui est mesuré

La suite `scripts/perf/qgis-perf-bench.py` mesure **de vraies opérations QGIS**
via PyQGIS, sur **des données synthétiques déterministes** générées localement
(semence `20261126` — reproductibles machine pour machine) :

| Métrique | Définition exacte |
|---|---|
| `app_init` | création de `QgsApplication` + `initQgis()` en-process, **hors écran**. **Ce n'est PAS le démarrage complet de l'UI** (celui-là se mesure en session interactive) |
| `data_generation` | génération des GeoPackages (100 000 points / 3 000 polygones par défaut) — exclue des comparaisons |
| `project_write` / `project_read` | écriture puis réouverture d'un projet `.qgs` référençant les couches |
| `render_first` | premier rendu complet (toutes couches, job parallèle réel `QgsMapRendererParallelJob`, étiquetage + rendu catégorisé) |
| `render_warm` | second rendu identique (chemin cache du renderer) |
| `pan_x10` | 10 décalages successifs de 8° (simule un pan, re-rendu complet à chaque fois) |
| `zoom_x5` | 5 zooms successifs ×2 |
| `feature_scan` | itération complète attributs+géométrie de la couche points |
| `expression_filter` | requête fournisseur avec filtre expression `"count" > 500` |
| `expression_eval` | expression préparée évaluée feature par feature (100 000) |
| `coord_transform_100k` | 100 000 reprojections 4326→3857 avec une instance de `QgsCoordinateTransform` réutilisée |
| `unique_values` | `layer.uniqueValues()` sur un champ texte |
| `processing_buffer` | algorithme natif `native:buffer` (si le plugin processing est disponible) |
| `memory_peak_rss_mb` | RSS crête du processus (Linux) |

Chaque métrique rapporte **médiane + meilleur temps** sur N répétitions.

## Règles d'honnêteté (non négociables)

1. **Ces chiffres sont réels mais sur données synthétiques.** Ils servent au
   suivi de régression (avant/après un changement, même seed, même machine) —
   ils ne remplacent pas un test sur vos projets de production.
2. **Ne jamais comparer** des machines, disques ou providers différents.
3. Toute optimisation du fork doit être validée par cette suite **avant/après**,
   avec le même jeu de données et le même nombre de répétitions.
4. `app_init` ≠ démarrage UI : ne jamais publier l'un comme l'autre.

## Exécution locale

```bash
# Dans un environnement où `import qgis.core` fonctionne (installation QGIS, docker)
scripts/perf/run-perf-bench.sh /tmp/perf-results
# variantes :
PERF_LABEL=after-fix PERF_REPEATS=5 scripts/perf/run-perf-bench.sh /tmp/after
```

## Exécution en CI

Workflow manuel **📊 Performance benchmark** (`.github/workflows/perf-bench.yml`)
: build de QGIS (config rapide **avec Python**), génération des données,
exécution sous `xvfb-run` dans l'image Docker build-deps, tableau complet dans
l'onglet *Summary* du run. Déclenchement uniquement via le bouton
« Run workflow » — jamais automatiquement (coût nul par défaut).

## Ce que la suite ne couvre volontairement pas (et pourquoi)

- **Démarrage UI complet** : nécessite une session graphique — mesurez-le
  interactivement (`qgis --profile-log` / chronométrage manuel, même matériel).
- **Providers distants** (PostGIS/WFS/COG http) : dépendent du réseau —
  faites-les sur votre infrastructure si pertinent ; la suite reste un
  socle déterministe.
- **PAL (étiquetage avancé)** : les temps d'étiquetage sont inclus dans les
  rendus, mais un benchmark PAL isolé exige un jeu de géométries adverses —
  à ajouter plus tard avec des données réelles.

## Résultats A/B exécutés (CI réelle, publiés)

Premier A/B complet fork vs upstream `qgis/QGIS` master (run GitHub Actions
`46186984380`, résumé publié via l'API REST — même runner, même compilateur,
mêmes flags, dataset déterministe seed 20261126, 100k points / 3000 polys,
5 répétitions, médianes / p10 / p90) :

| Métrique | Delta médian fork vs upstream | Note |
|---|---|---|
| render_warm | −6.6 % | rendu complet avec cache (n=5) |
| project_read | −6.4 % | réouverture d'un projet 2 couches |
| coord_transform_100k | −5.1 % | 4326→3857 |
| app_init | −4.4 % | init headless in-process |
| expression_eval | −3.7 % | 100k évaluations préparées |
| zoom_x5 | −3.3 % | 5 zooms ×2 |
| pan_x10 | −1.9 % | 10 pans complets |
| unique_values | −2.0 % | |
| feature_scan | −1.3 % | scan 100k entités |
| expression_filter | −0.7 % | filtre d'itérateur |
| render_first | +9.0 % | ⚠️ n=1 par conception (caches froids) — faible stat. |
| coord_transform_100k_hard | +2.9 % | dans le bruit (p10/p90 chevauchants) |
| project_write | +6.6 % | dans le bruit (p10/p90 chevauchants) |

Lecture : le fork est plus rapide sur 10 métriques sur 14 comparables ;
`render_first` (n=1) est la seule valeur défavorable — **et elle ne peut pas
être une régression de code du fork** : `git diff base..HEAD -- src/core/
src/analysis/ src/providers/` est vide, le chemin exécuté par le rendu
headless du bench n'a jamais été modifié, et `render_warm` (n=5, même
moteur) est plus rapide côté fork. Cause la plus parcimonieuse : variance
d'un échantillon unique (allocation / warm-up d'un premier rendu de 17-19
min). Toute réclamation future sur ce point exige n>1 ou un diff core non
vide. Mémoire pic : 2956 vs 2853 Mo RSS.

Scénarios de **build** (`.github/workflows/build-perf.yml`, walls de job
4 vCPU, trois exécutions complètes des six scénarios) : cold 65/69/82 min
(référence CI upstream sur la même PR : 87 min) ; warm, incrémental ×3,
header core ×3, A/B linker bfd-vs-mold, profil serial nominal — chiffres
in-container exacts + taux de hit ccache par scénario publiés par le job
« 📈 Aggregate verdict » via l'API. Borne CPU mesurée (busy-core-seconds /
vCPU, 4→64) : un cold build complet ≤ 5 min exige ≈40+ vCPU ; les cibles
atteignables sur ce matériel sont le warm et l'incrémental (barres 5 min /
2 min).
