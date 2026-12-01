# Attribution de la croissance lente (généré par scripts/unreal/memoire/analyse.py --attribution)

Pentes par régression linéaire sur les relevés du système à partir de 300 s (Mo/min). Footprint : catégories de `footprint` ; vmmap : sale + échangée par région ; heap : octets par classe du malloc système.

## dev-scenario-r1

Durée 1800 s ; empreinte 3043.0 → 3760.0 Mo ; pente après 300 s : **18.91 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 15.01 | 233.0 | 589.0 |
| IOAccelerator (graphics) | 1.971 | 1204.0 | 1265.0 |
| app-specific tag 2 | 1.859 | 527.0 | 571.0 |
| MALLOC metadata | 0.059 | 1.7 | 3.1 |
| stack | 0.007 | 1.5 | 1.7 |
| page table | 0.006 | 2.6 | 2.7 |
| __DATA | 0.005 | 7.1 | 7.3 |
| __CTF | 0.0 | 0.0 | 0.0 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 12.465 | 338.6 | 587.9 |
| Memory Tag | 5.245 | 227.4 | 332.3 |
| MALLOC metadata | 0.048 | 2.06 | 3.03 |
| page table in kernel | 0.007 | 2.6 | 2.74 |
| Stack | 0.007 | 1.55 | 1.69 |
| __DATA | 0.003 | 7.22 | 7.28 |
| MALLOC guard page | 0.0 | 0.0 | 0.0 |
| __OBJC_RO | 0.0 | 0.0 | 0.0 |

## dev-scenario-r2

Durée 1800 s ; empreinte 1413.0 → 3535.0 Mo ; pente après 300 s : **13.42 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 8.658 | 158.0 | 376.0 |
| IOAccelerator (graphics) | 1.993 | 1273.0 | 1254.0 |
| app-specific tag 2 | 1.841 | 526.0 | 571.0 |
| Owned physical footprint (unmapped) | 0.862 | 274.0 | 274.0 |
| MALLOC metadata | 0.035 | 1.4 | 2.3 |
| page table | 0.006 | 2.5 | 2.6 |
| stack | 0.005 | 1.5 | 1.6 |
| IOAccelerator | 0.002 | 0.3 | 0.4 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 8.785 | 199.7 | 375.4 |
| Memory Tag | 1.61 | 329.9 | 362.1 |
| MALLOC metadata | 0.035 | 1.53 | 2.23 |
| page table in kernel | 0.006 | 2.52 | 2.64 |
| Stack | 0.003 | 1.56 | 1.61 |
| Activity Tracing | 0.001 | 0.03 | 0.05 |
| Stack (reserved) | 0.0 | 0.0 | 0.0 |
| MALLOC guard page | 0.0 | 0.0 | 0.0 |

## ship-r1

Durée 1800 s ; empreinte 2879.0 → 2959.0 Mo ; pente après 300 s : **2.21 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 1.028 | 109.0 | 137.0 |
| app-specific tag 2 | 0.786 | 444.0 | 463.0 |
| IOAccelerator (graphics) | 0.304 | 1206.0 | 1221.0 |
| Owned physical footprint (unmapped) | 0.047 | 79.0 | 80.0 |
| stack | 0.006 | 1.5 | 1.6 |
| MALLOC metadata | 0.003 | 1.2 | 1.3 |
| IOAccelerator | 0.003 | 0.3 | 0.4 |
| page table | 0.001 | 2.4 | 2.5 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| IOAccelerator (graphics) | 5.14 | 1167.8 | 1270.6 |
| MALLOC_SMALL | 1.125 | 113.8 | 136.3 |
| page table in kernel | 0.006 | 2.38 | 2.49 |
| IOAccelerator | 0.005 | 0.34 | 0.44 |
| MALLOC metadata | 0.005 | 1.17 | 1.27 |
| Stack | 0.004 | 1.5 | 1.58 |
| unused but dirty shlib __DATA | 0.001 | 4.97 | 4.98 |
| Stack (reserved) | 0.0 | 0.0 | 0.0 |

## ship-r2

Durée 1800 s ; empreinte 2895.0 → 3060.0 Mo ; pente après 300 s : **4.73 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 3.447 | 148.0 | 233.0 |
| app-specific tag 2 | 0.789 | 450.0 | 469.0 |
| IOAccelerator (graphics) | 0.431 | 1209.0 | 1219.0 |
| Owned physical footprint (unmapped) | 0.047 | 79.0 | 80.0 |
| MALLOC metadata | 0.014 | 1.3 | 1.7 |
| page table | 0.006 | 2.4 | 2.5 |
| stack | 0.002 | 1.5 | 1.6 |
| IOAccelerator | 0.001 | 0.3 | 0.4 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| IOAccelerator (graphics) | 4.88 | 1172.8 | 1270.4 |
| Memory Tag | 4.02 | 111.9 | 192.3 |
| MALLOC_SMALL | 2.5 | 182.2 | 232.2 |
| MALLOC metadata | 0.009 | 1.44 | 1.62 |
| IOAccelerator | 0.005 | 0.3 | 0.39 |
| page table in kernel | 0.004 | 2.41 | 2.5 |
| Stack (reserved) | 0.0 | 0.0 | 0.0 |
| MALLOC guard page | 0.0 | 0.0 | 0.0 |

