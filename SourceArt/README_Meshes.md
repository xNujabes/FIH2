# FIH2 – Meshes low poly (SourceArt)

Générés par `SourceArt/_Scripts/fih2_meshgen.py` (Blender 5.3, via le MCP Blender), à partir des fiches de référence et de `art/prompts-meshes-et-animations.md`. Les générateurs IA (Hyper3D, Meshy…) n'étaient pas activés : les meshes sont modélisés en Python, ce qui garantit les boucles d'arêtes, les masques de couleur de vertex et les budgets.

Pour régénérer un asset, dans la console Python de Blender :

```python
p = r"C:\Users\koris\GTECH\Sandbox\FIH2\SourceArt\_Scripts\fih2_meshgen.py"
g = {}; exec(compile(open(p, encoding="utf-8").read(), p, "exec"), g)
g["build_fucus"]()      # ou build_vesicle, build_stones, build_fish, build_egg, build_sand, build_seabed_outer, build_all
```

Tous les réglages (tailles, nombre de segments, couleurs, graines aléatoires) sont dans les dictionnaires en tête de chaque section du script.

## Conventions d'export

- 1 unité Blender = 1 m. Export FBX « FBX Units Scale » : Unreal reçoit des centimètres.
- Avant = +X, haut = +Z. Chaque mesh est exporté à l'origine (pivot conservé à l'import).
- Flat shading : smoothing groups par face. À l'import : *Normal Import Method = Import Normals*.
- **UV0 = palette partagée** `Shared/T_FIH2_Palette.png` (64 × 64, cases de 8 px). Chaque face pointe le centre d'une case. Dans Unreal : *Filter = Nearest*, *Mip Gen = NoMipmaps*, *sRGB* activé.
- **Couleur de vertex `Col`** (à l'import : *Vertex Color Import Option = Replace*). Valeurs brutes, sans conversion sRGB :

| Mesh | R | G | B |
|---|---|---|---|
| Poissons | 0 museau → 1 bout de la queue (amplitude de nage) | 0 → 1 de la base au bord des nageoires pectorales et dorsale (frémissement) | 0 |
| Fucus | 0 crampon → 1 pointes (ondulation) | phase aléatoire par fronde (0–1), pour désynchroniser | 0 |
| Pierres, grains | teinte RGB (gris, ocre en haut, vert d'algue à la base) | | |
| Vésicule, œuf | blanc (non utilisé) | | |

Les matériaux portent les noms attendus dans Unreal ; dans Blender ce sont de simples aperçus (palette × couleur de vertex).

## Inventaire

| Mesh | Triangles | Budget | Taille de modélisation | Pivot | Matériaux |
|---|---|---|---|---|---|
| SM_Fucus_A | 2 005 | 1 500 – 2 500 | 0,50 m de haut | centre du crampon, au sol | M_Fucus |
| SM_Fucus_B | 2 429 | 1 500 – 2 500 | 0,48 m | idem | M_Fucus |
| SM_Fucus_C (fin) | 2 213 | 1 500 – 2 500 | 0,55 m | idem | M_Fucus |
| SM_Fucus_Young | 333 | 300 – 600 | 0,18 m | idem | M_Fucus |
| SM_FucusVesicle | 180 | ≤ 200 | Ø 2 cm | base de la tige | M_FucusVesicle |
| SM_FucusVesicle_Pair | 192 | ≤ 200 | 3,4 cm | base de la tige | M_FucusVesicle |
| SM_Stone_01 (bloc arrondi) | 280 | 100 – 500 | 0,57 m | bas de la pierre | M_SeabedRock |
| SM_Stone_02 (dalle en couches) | 138 | | 0,62 m | idem | M_SeabedRock |
| SM_Stone_03 (roche fendue) | 104 | | 0,44 m | idem | M_SeabedRock |
| SM_Stone_04 (galet ovale) | 106 | | 0,30 m | idem | M_SeabedRock |
| SM_Stone_05 (petit galet) | 86 | | 0,17 m | idem | M_SeabedRock |
| SM_Fish_DiplodusCervinus | 1 124 | 1 500 – 2 500 | 0,35 m | centre de la boîte englobante | M_Fish, M_Fish_Fins |
| SM_Fish_DiplodusCervinus_Fry | 476 | 500 – 900 | 0,35 m (voir note) | idem | M_Fish, M_Fish_Fins |
| SM_FishEgg_Shell | 320 | 300 – 500 au total | Ø 4 cm | centre de l'œuf | M_FishEgg_Shell |
| SM_FishEgg_Embryo | 120 | (488) | 1,6 cm | centre de masse = centre de l'œuf | M_FishEgg_Embryo |
| SM_FishEgg_Oil | 48 | | Ø 4 mm | centre de l'œuf (sommets décalés) | M_FishEgg_Oil |
| SM_SandGrain_01 / 02 / 03 | 32 / 32 / 20 | 20 – 60 | ~1 cm | centre | M_SandGrain |
| SM_SeabedOuter | 5 038 | – | 900 × 900 (unités du fond) | même repère que SM_SeabedTank | M_SeabedSand, M_SeabedRock |

## Notes par asset

- **Fucus** : frondes en rubans fermés à section losange (nervure centrale visible), 3 à 4 segments par fronde, pointes renflées et bifides. Sockets `Fruit_0`, `Fruit_1`, `Fruit_2` aux pointes les plus hautes (pas de socket sur le jeune). Collision : capsule, à faire dans Unreal.
- **Vésicule** : surfaces fermées et étanches (0 arête non-manifold), prêtes pour la fracture GC_Food. L'état pourri se fait dans le matériau.
- **Pierres** : enveloppes convexes à larges facettes, base plate. La teinte est en couleur de vertex : M_SeabedRock doit multiplier sa couleur par `VertexColor` pour en profiter (aujourd'hui il ne le fait pas).
- **Poissons** : corps en sections verticales régulières (14 boucles pour l'adulte, 9 pour l'alevin) ; nageoires en plans à 2 faces ; 5 bandes sombres. Slot 1 = nageoires (permet des nageoires translucides pour l'alevin ; peut recevoir le même matériau que le corps). Le WPO doit être dans une Material Function partagée par les deux slots.
- **Alevin** : modélisé à la même longueur nominale que l'adulte (0,35 m) avec les mêmes axe et pivot. Une même échelle dans BP_Fish donne donc la même longueur pour les deux meshes : pas de saut de taille au passage alevin → adulte.
- **Échelle** : l'ancien SM_Fish_ConvictTang mesure 1 m. Le sar fait 0,35 m : prévoir l'échelle dans BP_Fish (environ × 2,9 pour garder la taille actuelle à l'écran).
- **Œuf** : 3 meshes à placer au même endroit dans BP_FishEgg (aucun décalage à saisir). L'œuf mort ne demande pas de mesh à part.
- **Fond prolongé** : `SM_SeabedOuter` est un anneau soudé au bord de `SM_SeabedTank` (les 136 sommets du bord sont communs, aucune fente), qui s'étend jusqu'à 900 × 900 et remonte doucement vers l'horizon avec des crêtes basses. `SM_SeabedTank` n'est pas modifié (collision, tag SupportSurface et zone de jeu inchangés). L'anneau peut se passer de collision.
