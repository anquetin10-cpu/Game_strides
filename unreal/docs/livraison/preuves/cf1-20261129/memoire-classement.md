# Classement des passes (généré par scripts/unreal/memoire/analyse.py)

| passe | relief | LLM | durée (s) | pic (Mo) | t pic (s) | plateau (Mo) | pente (Mo/min) | relief : durée (s) / hausse (Mo) | image médiane (ms) | GC | classe |
|---|---|---|---|---|---|---|---|---|---|---|---|
| base-r1 | normal | non | 615.9 | 3040.0 | 514.4 | 2983.3 | 8.34 | 0.46 / 118.6 | 26.5 | 10.0 | croissance lente |

## Par configuration (moyenne des répétitions)

```json
{
 "base": {
  "passes": [
   "base-r1"
  ],
  "pic_mo": 3040.0,
  "pic_ecart_entre_passes_mo": null,
  "plateau_mo": 2983.3,
  "plateau_ecart_entre_passes_mo": null,
  "pente_mo_par_min": 8.3,
  "image_ms_mediane": 26.5,
  "relief_duree_s": 0.46,
  "relief_hausse_mo": 118.6,
  "classes": [
   "croissance lente"
  ],
  "seuil_pic_iphone_mo": 1536
 }
}
```

## Motifs

- base-r1 : croissance lente : pente du plateau 8.3 Mo/min
