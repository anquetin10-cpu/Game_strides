# Classement des passes (généré par scripts/unreal/memoire/analyse.py)

| passe | relief | LLM | durée (s) | pic (Mo) | t pic (s) | plateau (Mo) | pente (Mo/min) | relief : durée (s) / hausse (Mo) | image médiane (ms) | GC | classe |
|---|---|---|---|---|---|---|---|---|---|---|---|
| base-r1 | normal | non | 616.1 | 6379.0 | 532.3 | 6307.6 | 12.38 | 29.62 / 3436.9 | 23.27 | 10.0 | rétention |
| base-r2 | normal | non | 616.2 | 6383.0 | 531.3 | 6305.1 | 11.55 | 29.36 / 3437.6 | 23.17 | 10.0 | rétention |
| coll-deferred-llm-r1 | deferred | oui | 619.2 | 3087.4 | 507.8 | 3029.5 | 11.06 | 0.56 / 120.6 | 23.6 | 10.0 | rétention |
| coll-deferred-llm-r2 | deferred | oui | 609.4 | 3073.4 | 498.8 | 3016.0 | 10.53 | 0.55 / 120.0 | 25.23 | 10.0 | rétention |
| coll-deferred-r1 | deferred | non | 608.5 | 3130.8 | 501.4 | 3066.6 | 11.1 | 0.54 / 118.6 | 23.15 | 10.0 | rétention |
| coll-deferred-r2 | deferred | non | 609.2 | 3050.7 | 501.6 | 2982.6 | 10.84 | 0.48 / 125.7 | 23.53 | 10.0 | rétention |
| coll-off-llm-r1 | off | oui | 611.8 | 3064.1 | 496.8 | 2979.9 | 11.72 | 0.05 / 69.9 | 23.31 | 10.0 | rétention |
| coll-off-llm-r2 | off | oui | 608.3 | 3030.1 | 502.6 | 2967.4 | 10.74 | 0.06 / 70.5 | 25.18 | 10.0 | rétention |
| coll-off-r1 | off | non | 605.7 | 3020.4 | 496.8 | 2944.4 | 11.49 | 0.04 / 69.5 | 23.06 | 10.0 | rétention |
| coll-off-r2 | off | non | 605.6 | 3018.9 | 587.2 | 2948.5 | 10.01 | 0.04 / 69.7 | 23.38 | 10.0 | rétention |
| llm-r1 | normal | oui | 618.7 | 6403.1 | 541.4 | 6331.1 | 13.44 | 36.21 / 3438.7 | 23.6 | 10.0 | rétention |
| llm-r2 | normal | oui | 619.1 | 6405.2 | 556.9 | 6333.4 | 12.22 | 38.21 / 3440.2 | 23.47 | 10.0 | rétention |

## Par configuration (moyenne des répétitions)

```json
{
 "base": {
  "passes": [
   "base-r1",
   "base-r2"
  ],
  "pic_mo": 6381.0,
  "pic_ecart_entre_passes_mo": 4.0,
  "plateau_mo": 6306.4,
  "plateau_ecart_entre_passes_mo": 2.5,
  "pente_mo_par_min": 12.0,
  "image_ms_mediane": 23.2,
  "relief_duree_s": 29.49,
  "relief_hausse_mo": 3437.2,
  "classes": [
   "rétention",
   "rétention"
  ],
  "seuil_pic_iphone_mo": 1536
 },
 "coll-deferred-llm": {
  "passes": [
   "coll-deferred-llm-r1",
   "coll-deferred-llm-r2"
  ],
  "pic_mo": 3080.4,
  "pic_ecart_entre_passes_mo": 14.0,
  "plateau_mo": 3022.8,
  "plateau_ecart_entre_passes_mo": 13.5,
  "pente_mo_par_min": 10.8,
  "image_ms_mediane": 24.4,
  "relief_duree_s": 0.56,
  "relief_hausse_mo": 120.3,
  "classes": [
   "rétention",
   "rétention"
  ],
  "pic_moins_base_mo": -3300.6,
  "plateau_moins_base_mo": -3283.6
 },
 "coll-deferred": {
  "passes": [
   "coll-deferred-r1",
   "coll-deferred-r2"
  ],
  "pic_mo": 3090.8,
  "pic_ecart_entre_passes_mo": 80.1,
  "plateau_mo": 3024.6,
  "plateau_ecart_entre_passes_mo": 84.0,
  "pente_mo_par_min": 11.0,
  "image_ms_mediane": 23.3,
  "relief_duree_s": 0.51,
  "relief_hausse_mo": 122.2,
  "classes": [
   "rétention",
   "rétention"
  ],
  "pic_moins_base_mo": -3290.2,
  "plateau_moins_base_mo": -3281.8
 },
 "coll-off-llm": {
  "passes": [
   "coll-off-llm-r1",
   "coll-off-llm-r2"
  ],
  "pic_mo": 3047.1,
  "pic_ecart_entre_passes_mo": 34.0,
  "plateau_mo": 2973.7,
  "plateau_ecart_entre_passes_mo": 12.5,
  "pente_mo_par_min": 11.2,
  "image_ms_mediane": 24.2,
  "relief_duree_s": 0.06,
  "relief_hausse_mo": 70.2,
  "classes": [
   "rétention",
   "rétention"
  ],
  "pic_moins_base_mo": -3333.9,
  "plateau_moins_base_mo": -3332.7
 },
 "coll-off": {
  "passes": [
   "coll-off-r1",
   "coll-off-r2"
  ],
  "pic_mo": 3019.7,
  "pic_ecart_entre_passes_mo": 1.5,
  "plateau_mo": 2946.4,
  "plateau_ecart_entre_passes_mo": 4.1,
  "pente_mo_par_min": 10.8,
  "image_ms_mediane": 23.2,
  "relief_duree_s": 0.04,
  "relief_hausse_mo": 69.6,
  "classes": [
   "rétention",
   "rétention"
  ],
  "pic_moins_base_mo": -3361.3,
  "plateau_moins_base_mo": -3360.0
 },
 "llm": {
  "passes": [
   "llm-r1",
   "llm-r2"
  ],
  "pic_mo": 6404.1,
  "pic_ecart_entre_passes_mo": 2.1,
  "plateau_mo": 6332.2,
  "plateau_ecart_entre_passes_mo": 2.3,
  "pente_mo_par_min": 12.8,
  "image_ms_mediane": 23.5,
  "relief_duree_s": 37.21,
  "relief_hausse_mo": 3439.4,
  "classes": [
   "rétention",
   "rétention"
  ],
  "pic_moins_base_mo": 23.1,
  "plateau_moins_base_mo": 25.8
 }
}
```

## Motifs

- base-r1 : rétention : pente du plateau 12.4 Mo/min
- base-r2 : rétention : pente du plateau 11.6 Mo/min
- coll-deferred-llm-r1 : rétention : pente du plateau 11.1 Mo/min
- coll-deferred-llm-r2 : rétention : pente du plateau 10.5 Mo/min
- coll-deferred-r1 : rétention : pente du plateau 11.1 Mo/min
- coll-deferred-r2 : rétention : pente du plateau 10.8 Mo/min
- coll-off-llm-r1 : rétention : pente du plateau 11.7 Mo/min
- coll-off-llm-r2 : rétention : pente du plateau 10.7 Mo/min
- coll-off-r1 : rétention : pente du plateau 11.5 Mo/min
- coll-off-r2 : rétention : pente du plateau 10.0 Mo/min
- llm-r1 : rétention : pente du plateau 13.4 Mo/min
- llm-r2 : rétention : pente du plateau 12.2 Mo/min
