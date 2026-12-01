# Attribution de la croissance lente (généré par scripts/unreal/memoire/analyse.py --attribution)

Pentes par régression linéaire sur les relevés du système à partir de 300 s (Mo/min). Footprint : catégories de `footprint` ; vmmap : sale + échangée par région ; heap : octets par classe du malloc système.

## enjeu-scenario-r1

Durée 1800 s ; empreinte 3184.0 → 3588.0 Mo ; pente après 300 s : **12.56 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 8.684 | 165.0 | 380.0 |
| IOSurface | 1.894 | 11.0 | 53.0 |
| app-specific tag 2 | 1.803 | 531.0 | 577.0 |
| IOAccelerator (graphics) | 0.108 | 1252.0 | 1255.0 |
| MALLOC metadata | 0.035 | 1.4 | 2.3 |
| __DATA | 0.006 | 7.3 | 7.3 |
| page table | 0.006 | 2.5 | 2.7 |
| CoreUI image data | 0.005 | 0.2 | 0.3 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 8.647 | 163.7 | 378.1 |
| IOSurface | 1.928 | 10.62 | 52.8 |
| owned unmapped (graphics) | 0.04 | 1024.0 | 1025.39 |
| MALLOC metadata | 0.036 | 1.41 | 2.27 |
| IOAccelerator (graphics) | 0.02 | 1241.6 | 1250.7 |
| MALLOC_SMALL (empty) | 0.014 | 1.2 | 1.67 |
| page table in kernel | 0.006 | 2.54 | 2.68 |
| Stack | 0.006 | 1.39 | 1.52 |

| heap (classe) | pente (Mo/min) | objets/min | début (Mo) | fin (Mo) |
|---|---|---|---|---|
| CFData ObjC CoreFoundation | 3.728 | 37860 | 19.87 | 112.59 |
| CFString ObjC CoreFoundation | 3.374 | 37862 | 19.0 | 102.9 |
| @autoreleasepool content C libobjc.A.dylib | 0.595 | 152 | 3.25 | 18.06 |
| non-object | 0.492 | 19 | 97.73 | 107.94 |
| CAMetalDrawable ObjC QuartzCore | 0.421 | 1970 | 2.25 | 12.72 |
| NSMutableArray ObjC CoreFoundation | 0.18 | 3942 | 1.02 | 5.51 |
| IOSurfaceSharedEvent ObjC IOSurface | 0.09 | 1970 | 0.48 | 2.73 |
| NSMutableDictionary (Storage) C CoreFoundation | 0.014 | 20 | 0.52 | 0.83 |
| MTLResourceList ObjC Metal | 0.012 | 0 | 5.67 | 5.91 |
| Class.methodCache._buckets (bucket_t) C libobjc.A.dylib | 0.004 | 8 | 0.39 | 0.48 |

## essai-sans-trad-parallele-r1

Durée 900 s ; empreinte 2874.0 → 2975.0 Mo ; pente après 300 s : **6.28 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 4.919 | 139.0 | 188.0 |
| app-specific tag 2 | 1.282 | 490.0 | 503.0 |
| Owned physical footprint (unmapped) | 0.128 | 79.0 | 80.0 |
| MALLOC metadata | 0.018 | 1.3 | 1.5 |
| page table | 0.013 | 2.4 | 2.5 |
| stack | 0.011 | 1.4 | 1.5 |
| __FONT_DATA | 0.0 | 0.0 | 0.0 |
| __DATA | 0.0 | 7.3 | 7.3 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 4.92 | 136.4 | 185.6 |
| Memory Tag | 2.75 | 392.8 | 420.3 |
| MALLOC metadata | 0.019 | 1.31 | 1.5 |
| Stack | 0.012 | 1.36 | 1.48 |
| page table in kernel | 0.003 | 2.43 | 2.46 |
| MALLOC_NANO metadata | 0.0 | 0.08 | 0.08 |
| CoreUI image data | 0.0 | 0.25 | 0.25 |
| MALLOC | 0.0 | 0.12 | 0.12 |

| heap (classe) | pente (Mo/min) | objets/min | début (Mo) | fin (Mo) |
|---|---|---|---|---|
| CFData ObjC CoreFoundation | 1.825 | 17445 | 9.32 | 27.57 |
| CFString ObjC CoreFoundation | 1.749 | 17445 | 9.91 | 27.41 |
| CAMetalDrawable ObjC QuartzCore | 0.532 | 2492 | 2.71 | 8.03 |
| @autoreleasepool content C libobjc.A.dylib | 0.275 | 70 | 1.48 | 4.23 |
| NSMutableArray ObjC CoreFoundation | 0.228 | 4984 | 1.22 | 3.5 |
| IOSurfaceSharedEvent ObjC IOSurface | 0.114 | 2492 | 0.58 | 1.72 |
| non-object | 0.104 | 30 | 95.31 | 96.35 |
| BSXPCCoder ObjC BaseBoard | 0.0 | 0 | 0.0 | 0.0 |
| _WMWindowShadowProperties ObjC WindowManagement | 0.0 | 0 | 0.0 | 0.0 |
| xpc_pipe_t ObjC libxpc.dylib | 0.0 | 0 | 0.0 | 0.0 |

## shipping-titre-r1

Durée 1200 s ; empreinte 2838.0 → 2937.0 Mo ; pente après 300 s : **2.17 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 0.998 | 117.0 | 132.0 |
| app-specific tag 2 | 0.625 | 449.0 | 458.0 |
| IOAccelerator (graphics) | 0.422 | 1182.0 | 1210.0 |
| Owned physical footprint (unmapped) | 0.096 | 79.0 | 80.0 |
| MALLOC metadata | 0.008 | 1.2 | 1.3 |
| stack | 0.007 | 1.4 | 1.5 |
| __FONT_DATA | 0.0 | 0.0 | 0.0 |
| __DATA | 0.0 | 5.5 | 5.5 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 1.006 | 116.0 | 130.9 |
| Memory Tag | 0.766 | 187.4 | 197.2 |
| IOAccelerator (graphics) | 0.012 | 1167.8 | 1168.0 |
| MALLOC metadata | 0.003 | 1.2 | 1.25 |
| IOAccelerator | 0.002 | 0.3 | 0.34 |
| page table in kernel | 0.002 | 2.39 | 2.43 |
| Stack | 0.002 | 1.42 | 1.45 |
| unused but dirty shlib __DATA | 0.001 | 4.97 | 4.98 |

| heap (classe) | pente (Mo/min) | objets/min | début (Mo) | fin (Mo) |
|---|---|---|---|---|
| CAMetalDrawable ObjC QuartzCore | 0.502 | 2348 | 2.18 | 9.66 |
| NSMutableArray ObjC CoreFoundation | 0.215 | 4695 | 0.98 | 4.19 |
| IOSurfaceSharedEvent ObjC IOSurface | 0.107 | 2348 | 0.47 | 2.07 |
| non-object | 0.083 | 23 | 90.58 | 91.69 |
| MTLResourceList ObjC Metal | 0.034 | 1 | 3.84 | 4.41 |
| AGXG14GFamilyBuffer ObjC AGXMetalG14G | 0.013 | 30 | 3.0 | 3.21 |
| IOGPUMetalPooledResource ObjC IOGPU | 0.005 | 13 | 0.54 | 0.62 |
| AGXG14GFamilyRenderContext._impl (malloc) C AGXMetalG14G | 0.005 | 0 | 0.0 | 0.08 |
| @autoreleasepool content C libobjc.A.dylib | 0.003 | 1 | 0.11 | 0.16 |
| AGXG14GFamilyComputeContext._impl (malloc) C AGXMetalG14G | 0.002 | 0 | 0.0 | 0.0 |

## titre-ansi-msl-r1

Durée 960 s ; empreinte 3003.0 → 3108.0 Mo ; pente après 300 s : **10.34 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 6.664 | 614.0 | 682.0 |
| Owned physical footprint (unmapped) | 2.904 | 0.0 | 46.0 |
| IOAccelerator (graphics) | 0.756 | 1134.0 | 1154.0 |
| MALLOC metadata | 0.023 | 3.8 | 4.0 |
| stack | 0.009 | 1.4 | 1.5 |
| CoreUI image data | 0.0 | 0.2 | 0.2 |
| Owned physical footprint (unmapped) (graphics) | 0.0 | 1029.0 | 1029.0 |
| mapped file | 0.0 | 0.4 | 0.4 |

## titre-llm-r1

Durée 1500 s ; empreinte 2980.0 → 3163.0 Mo ; pente après 300 s : **8.25 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 5.922 | 135.0 | 252.0 |
| app-specific tag 2 | 1.394 | 494.0 | 521.0 |
| app-specific tag 3 | 0.708 | 39.0 | 62.0 |
| IOAccelerator (graphics) | 0.096 | 1167.0 | 1184.0 |
| Owned physical footprint (unmapped) | 0.069 | 79.0 | 80.0 |
| MALLOC metadata | 0.023 | 1.3 | 1.8 |
| page table | 0.004 | 2.5 | 2.6 |
| CoreUI image data | 0.0 | 0.2 | 0.2 |

## titre-msl-r1

Durée 900 s ; empreinte 2929.0 → 3051.0 Mo ; pente après 300 s : **10.93 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 8.372 | 160.0 | 240.0 |
| app-specific tag 2 | 1.746 | 500.0 | 519.0 |
| Owned physical footprint (unmapped) | 0.445 | 39.0 | 45.0 |
| IOAccelerator (graphics) | 0.354 | 1162.0 | 1170.0 |
| MALLOC metadata | 0.034 | 1.5 | 1.8 |
| page table | 0.008 | 2.4 | 2.5 |
| stack | 0.001 | 1.5 | 1.5 |
| CoreUI image data | 0.0 | 0.2 | 0.2 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 7.97 | 158.3 | 238.0 |
| Memory Tag | 3.16 | 652.9 | 684.5 |
| MALLOC_SMALL (empty) | 0.033 | 2.11 | 2.44 |
| MALLOC metadata | 0.031 | 1.5 | 1.81 |
| IOAccelerator (graphics) | 0.01 | 1168.1 | 1168.2 |
| page table in kernel | 0.008 | 2.44 | 2.52 |
| Performance tool data | 0.004 | 16.77 | 16.81 |
| MALLOC_NANO metadata | 0.0 | 0.02 | 0.02 |

| heap (classe) | pente (Mo/min) | objets/min | début (Mo) | fin (Mo) |
|---|---|---|---|---|
| CFData ObjC CoreFoundation | 3.206 | 27495 | 16.2 | 48.27 |
| CFString ObjC CoreFoundation | 2.937 | 27496 | 16.1 | 45.47 |
| @autoreleasepool content C libobjc.A.dylib | 0.867 | 111 | 4.68 | 13.35 |
| CAMetalDrawable ObjC QuartzCore | 0.48 | 1964 | 2.42 | 7.21 |
| NSMutableArray ObjC CoreFoundation | 0.24 | 3928 | 1.28 | 3.68 |
| IOSurfaceSharedEvent ObjC IOSurface | 0.12 | 1964 | 0.6 | 1.8 |
| calloc in grow_refs_and_insert(weak_entry_t*, objc_object**) C libobjc.A.dylib | 0.037 | 0 | 0.42 | 0.8 |
| AGXG14GFamilyBuffer ObjC AGXMetalG14G | 0.033 | 78 | 2.94 | 3.27 |
| MTLResourceList ObjC Metal | 0.023 | 0 | 3.7 | 3.94 |
| calloc in -[AGXG14GFamilyRenderContext initWithCommandBuffer:descriptor:subEncoderIndex:framebuffer:] C AGXMetalG14G | 0.015 | 0 | 0.18 | 0.33 |

## titre-sanssonde-r1

Durée 3000 s ; empreinte 2915.0 → 3412.0 Mo ; pente après 300 s : **9.61 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 7.495 | 157.0 | 487.0 |
| app-specific tag 2 | 1.858 | 498.0 | 580.0 |
| IOAccelerator (graphics) | 0.359 | 1185.0 | 1205.0 |
| MALLOC metadata | 0.029 | 1.4 | 2.7 |
| page table | 0.006 | 2.5 | 2.7 |
| stack | 0.004 | 1.4 | 1.5 |
| IOAccelerator | 0.003 | 0.3 | 0.4 |
| __FONT_DATA | 0.0 | 0.0 | 0.0 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 7.467 | 155.8 | 485.7 |
| MALLOC metadata | 0.03 | 1.36 | 2.67 |
| owned unmapped (graphics) | 0.027 | 1024.0 | 1026.48 |
| page table in kernel | 0.007 | 2.46 | 2.74 |
| MALLOC_SMALL (empty) | 0.004 | 1.31 | 1.19 |
| Stack | 0.004 | 1.38 | 1.5 |
| IOAccelerator | 0.003 | 0.34 | 0.44 |
| MALLOC_NANO metadata | 0.0 | 0.08 | 0.08 |

| heap (classe) | pente (Mo/min) | objets/min | début (Mo) | fin (Mo) |
|---|---|---|---|---|
| CFData ObjC CoreFoundation | 3.154 | 31797 | 17.14 | 156.46 |
| CFString ObjC CoreFoundation | 2.842 | 31796 | 16.43 | 141.97 |
| @autoreleasepool content C libobjc.A.dylib | 0.499 | 128 | 2.8 | 24.82 |
| CAMetalDrawable ObjC QuartzCore | 0.485 | 2272 | 2.63 | 24.07 |
| NSMutableArray ObjC CoreFoundation | 0.208 | 4543 | 1.18 | 10.37 |
| MTLResourceList ObjC Metal | 0.076 | 2 | 5.02 | 7.73 |
| IOSurfaceSharedEvent ObjC IOSurface | 0.054 | 1182 | 0.56 | 3.0 |
| non-object | 0.012 | -27 | 96.24 | 96.99 |
| IOGPUMetalPooledResource ObjC IOGPU | 0.006 | 16 | 0.56 | 0.78 |
| Class.methodCache._buckets (bucket_t) C libobjc.A.dylib | 0.003 | 5 | 0.39 | 0.51 |

## titre-sonde-r1

Durée 3000 s ; empreinte 2913.0 → 3453.0 Mo ; pente après 300 s : **10.14 Mo/min**.

| footprint (catégorie) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 7.696 | 154.0 | 498.0 |
| app-specific tag 2 | 1.882 | 497.0 | 581.0 |
| IOAccelerator (graphics) | 0.428 | 1173.0 | 1189.0 |
| IOSurface | 0.088 | 53.0 | 56.0 |
| MALLOC metadata | 0.031 | 1.4 | 2.8 |
| page table | 0.005 | 2.5 | 2.7 |
| stack | 0.002 | 1.3 | 1.5 |
| __FONT_DATA | 0.0 | 0.0 | 0.0 |

| vmmap (région) | pente (Mo/min) | début (Mo) | fin (Mo) |
|---|---|---|---|
| MALLOC_SMALL | 7.667 | 153.3 | 496.1 |
| IOSurface | 0.101 | 52.84 | 56.3 |
| MALLOC metadata | 0.031 | 1.39 | 2.75 |
| MALLOC_SMALL (empty) | 0.006 | 1.27 | 1.67 |
| page table in kernel | 0.005 | 2.46 | 2.71 |
| Stack | 0.002 | 1.34 | 1.48 |
| CoreGraphics | 0.001 | 0.06 | 0.08 |
| Activity Tracing | 0.001 | 0.03 | 0.05 |

| heap (classe) | pente (Mo/min) | objets/min | début (Mo) | fin (Mo) |
|---|---|---|---|---|
| CFData ObjC CoreFoundation | 3.231 | 32579 | 16.17 | 160.94 |
| CFString ObjC CoreFoundation | 2.912 | 32578 | 15.56 | 146.0 |
| @autoreleasepool content C libobjc.A.dylib | 0.511 | 131 | 2.64 | 25.55 |
| CAMetalDrawable ObjC QuartzCore | 0.497 | 2327 | 2.48 | 24.76 |
| NSMutableArray ObjC CoreFoundation | 0.213 | 4655 | 1.12 | 10.67 |
| non-object | 0.149 | 10 | 105.64 | 111.63 |
| MTLResourceList ObjC Metal | 0.061 | 1 | 3.84 | 6.56 |
| IOSurfaceSharedEvent ObjC IOSurface | 0.056 | 1232 | 0.53 | 3.0 |
| NSMutableDictionary (Storage) C CoreFoundation | 0.004 | 6 | 0.83 | 0.98 |
| IOGPUMetalPooledResource ObjC IOGPU | 0.002 | 6 | 0.51 | 0.63 |

