"""Jalon J5 (correction après contrôle) : architecture rendue en pleine résolution, matériaux du ciel (étoiles, nuages,
flaques de lumière des lampadaires).

1. Architecture, arbres, haies : l'import Interchange (import-world.py) a laissé Nanite ACTIF sur les maillages alors que
   le projet l'interdit (DefaultEngine.ini r.Nanite.ProjectEnabled=False, rendu mobile). Le moteur dessine alors le
   « maillage de repli » de Nanite, réduit à ~11 % des triangles (118 000 au lieu de 1 069 504 pour l'architecture) :
   poteaux penchés, pans en pointe (forme noire au poteau Chrono, P2 de J3b). Ce script coupe Nanite sur ces maillages ;
   la géométrie source (celle du .glb du web) est inchangée.
2. Texture du bruit des nuages (scripts/unreal/nuages-bruit.py) et trois matériaux sous /Game/World/Ciel :
   - M_StridesCielLueur : additif, sans éclairage, deux faces, SANS brouillard (Color × Opacity) : étoiles et lune.
     Avant, translucide et brouillé à 900 m : étoiles grises et faibles (contrôle J5) ;
   - M_StridesNuages : translucide, sans éclairage, sans brouillard : couche du web à 1 600 m (sky.js : p = position ×
     0,00042 + vent ; cov = smoothstep(Lo, Hi, fbm) ; estompée vers l'horizon smoothstep(0 ; 0,18 ; dir.y) ; × 0,92 ;
     dessous assombri mix(1 ; 0,55 ; smoothstep(0,55 ; 1 ; fbm))) ;
   - M_StridesFlaqueLampe : additif, sans éclairage, avec brouillard (web : fog true) : disque au dégradé radial du web
     (_buildLampPools : 1 au centre, 0,6 à 30 %, 0 au bord ≈ (1 − r)^1,3).

Usage (commandlet, éditeur fermé) :
  "$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" <uproject> -run=pythonscript \\
    -script=<dépôt>/scripts/unreal/j5-ciel-architecture.py -unattended -nosplash -nullrhi -trace=none -abslog=<journal>
Variable STRIDES_NUAGES_PNG : chemin du PNG produit par nuages-bruit.py.
Compte rendu : lignes « STRIDES-J5C … » du journal ; dernière ligne « STRIDES-J5C TERMINÉ ».
"""
import os

import unreal

eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
MP = unreal.MaterialProperty
CIEL = "/Game/World/Ciel"


def log(*a):
    unreal.log("STRIDES-J5C " + " ".join(str(x) for x in a))


# ------------------------------------------------------------------ 1. Nanite coupé
for folder in ("/Game/World/Meshes/Architecture", "/Game/World/Meshes/Trees", "/Game/World/Meshes/Hedges"):
    if not eal.does_directory_exist(folder):
        log("dossier absent", folder)
        continue
    n = cut = 0
    before = after = 0
    for p in eal.list_assets(folder, True, False):
        sm = eal.load_asset(p)
        if not isinstance(sm, unreal.StaticMesh):
            continue
        n += 1
        ns = sm.get_editor_property("nanite_settings")
        before += sm.get_num_triangles(0)
        if ns.get_editor_property("enabled"):
            ns.set_editor_property("enabled", False)
            sm.set_editor_property("nanite_settings", ns)  # notification : reconstruction du maillage
            eal.save_loaded_asset(sm, False)
            cut += 1
        after += sm.get_num_triangles(0)
    log("nanite", folder, "maillages", n, "coupés", cut, "triangles LOD0 avant", before, "après", after)

# ------------------------------------------------------------------ 2. Texture du bruit des nuages
png = os.environ.get("STRIDES_NUAGES_PNG", "")
tex_path = f"{CIEL}/T_StridesNuagesBruit"
if png and os.path.exists(png):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", png)
    task.set_editor_property("destination_path", CIEL)
    task.set_editor_property("destination_name", "T_StridesNuagesBruit")
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    at.import_asset_tasks([task])
tex = eal.load_asset(tex_path)
assert tex, "texture du bruit des nuages absente (STRIDES_NUAGES_PNG ?)"
tex.set_editor_property("srgb", False)
tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
tex.set_editor_property("address_x", unreal.TextureAddress.TA_WRAP)
tex.set_editor_property("address_y", unreal.TextureAddress.TA_WRAP)
tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
eal.save_loaded_asset(tex, False)
log("texture", tex_path, tex.blueprint_get_size_x(), "x", tex.blueprint_get_size_y())


# ------------------------------------------------------------------ 3. Matériaux
def new_material(name, blend, two_sided, fog):
    path = f"{CIEL}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = at.create_asset(name, CIEL, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", blend)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", two_sided)
    m.set_editor_property("use_translucency_vertex_fog", fog)  # « Apply Fogging »
    return m


def expr(m, cls, x, y, **props):
    e = mel.create_material_expression(m, cls, x, y)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def link(a, b, pin_b, pin_a=""):
    assert mel.connect_material_expressions(a, pin_a, b, pin_b), f"liaison {a.get_name()} -> {b.get_name()}.{pin_b}"


def finish(m):
    mel.layout_material_expressions(m)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, False)
    log("matériau", m.get_path_name(), "expressions", mel.get_num_material_expressions(m), "brouillard",
        m.get_editor_property("use_translucency_vertex_fog"), "mélange", m.get_editor_property("blend_mode"))


# Lueur du ciel (étoiles, lune) : Color × Opacity, additif, sans brouillard.
m = new_material("M_StridesCielLueur", unreal.BlendMode.BLEND_ADDITIVE, True, False)
c = expr(m, unreal.MaterialExpressionVectorParameter, -600, 0, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 1))
o = expr(m, unreal.MaterialExpressionScalarParameter, -600, 200, parameter_name="Opacity", default_value=1.0)
mul = expr(m, unreal.MaterialExpressionMultiply, -300, 0)
link(c, mul, "A")
link(o, mul, "B")
assert mel.connect_material_property(mul, "", MP.MP_EMISSIVE_COLOR)
finish(m)

# Flaque de lumière d'un lampadaire : Color × Opacity × (1 − 2·|uv − 0,5|)^1,3, additif, avec brouillard.
m = new_material("M_StridesFlaqueLampe", unreal.BlendMode.BLEND_ADDITIVE, False, True)
uv = expr(m, unreal.MaterialExpressionTextureCoordinate, -1200, 0)
ctr = expr(m, unreal.MaterialExpressionConstant2Vector, -1200, 150, r=0.5, g=0.5)
dist = expr(m, unreal.MaterialExpressionDistance, -1000, 0)
link(uv, dist, "A")
link(ctr, dist, "B")
two = expr(m, unreal.MaterialExpressionMultiply, -850, 0, const_b=2.0)
link(dist, two, "A")
inv = expr(m, unreal.MaterialExpressionOneMinus, -700, 0)
link(two, inv, "")
sat = expr(m, unreal.MaterialExpressionSaturate, -580, 0)
link(inv, sat, "")
pw = expr(m, unreal.MaterialExpressionPower, -450, 0, const_exponent=1.3)
link(sat, pw, "Base")
c = expr(m, unreal.MaterialExpressionVectorParameter, -450, 200, parameter_name="Color", default_value=unreal.LinearColor(1, .73, .4, 1))
o = expr(m, unreal.MaterialExpressionScalarParameter, -450, 350, parameter_name="Opacity", default_value=1.0)
m1 = expr(m, unreal.MaterialExpressionMultiply, -250, 0)
link(pw, m1, "A")
link(c, m1, "B")
m2 = expr(m, unreal.MaterialExpressionMultiply, -100, 0)
link(m1, m2, "A")
link(o, m2, "B")
assert mel.connect_material_property(m2, "", MP.MP_EMISSIVE_COLOR)
finish(m)

# Nuages : couche du web à 1 600 m.
m = new_material("M_StridesNuages", unreal.BlendMode.BLEND_TRANSLUCENT, True, False)
wp = expr(m, unreal.MaterialExpressionWorldPosition, -1600, 0)
wpm = expr(m, unreal.MaterialExpressionComponentMask, -1450, 0, r=True, g=True, b=False, a=False)
link(wp, wpm, "")
# p = position (m) × 0,00042 ; la texture couvre 8 unités de p : uv = position (cm) × 0,00042 / 100 / 8.
sc = expr(m, unreal.MaterialExpressionMultiply, -1300, 0, const_b=0.00042 / 100.0 / 8.0)
link(wpm, sc, "A")
wind = expr(m, unreal.MaterialExpressionVectorParameter, -1450, 200, parameter_name="Wind", default_value=unreal.LinearColor(0, 0, 0, 0))
windm = expr(m, unreal.MaterialExpressionComponentMask, -1300, 200, r=True, g=True, b=False, a=False)
link(wind, windm, "")
uvn = expr(m, unreal.MaterialExpressionAdd, -1150, 0)
link(sc, uvn, "A")
link(windm, uvn, "B")
ts = expr(m, unreal.MaterialExpressionTextureSample, -1000, 0, texture=tex, sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
link(uvn, ts, "UVs")
lo = expr(m, unreal.MaterialExpressionScalarParameter, -1000, 250, parameter_name="CoverLo", default_value=0.58)
hi = expr(m, unreal.MaterialExpressionScalarParameter, -1000, 350, parameter_name="CoverHi", default_value=0.9)
cov = expr(m, unreal.MaterialExpressionSmoothStep, -750, 0)
link(lo, cov, "Min")
link(hi, cov, "Max")
link(ts, cov, "Value", "R")
cam = expr(m, unreal.MaterialExpressionCameraVectorWS, -1000, 500)
camz = expr(m, unreal.MaterialExpressionComponentMask, -850, 500, r=False, g=False, b=True, a=False)
link(cam, camz, "")
up = expr(m, unreal.MaterialExpressionMultiply, -700, 500, const_b=-1.0)  # dir.y du web = −CameraVector.z
link(camz, up, "A")
fade = expr(m, unreal.MaterialExpressionSmoothStep, -550, 500, const_min=0.0, const_max=0.18)
link(up, fade, "Value")
op = expr(m, unreal.MaterialExpressionScalarParameter, -550, 650, parameter_name="Opacity", default_value=1.0)
a1 = expr(m, unreal.MaterialExpressionMultiply, -400, 300)
link(cov, a1, "A")
link(fade, a1, "B")
a2 = expr(m, unreal.MaterialExpressionMultiply, -250, 300, const_b=0.92)
link(a1, a2, "A")
a3 = expr(m, unreal.MaterialExpressionMultiply, -120, 300)
link(a2, a3, "A")
link(op, a3, "B")
assert mel.connect_material_property(a3, "", MP.MP_OPACITY)
dark = expr(m, unreal.MaterialExpressionSmoothStep, -750, -250, const_min=0.55, const_max=1.0)
link(ts, dark, "Value", "R")
shade = expr(m, unreal.MaterialExpressionLinearInterpolate, -550, -250, const_a=1.0, const_b=0.55)
link(dark, shade, "Alpha")
col = expr(m, unreal.MaterialExpressionVectorParameter, -550, -450, parameter_name="Color", default_value=unreal.LinearColor(1, 1, 1, 1))
e = expr(m, unreal.MaterialExpressionMultiply, -300, -300)
link(col, e, "A")
link(shade, e, "B")
assert mel.connect_material_property(e, "", MP.MP_EMISSIVE_COLOR)
finish(m)

log("TERMINÉ")
