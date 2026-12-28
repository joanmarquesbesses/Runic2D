# Runic3D — Context i Normes del Projecte

## Descripció
Branca de desenvolupament 3D del motor `Runic2D` (C++20, OpenGL 4.5, EnTT ECS, Premake5, GLFW, Glad, ImGui, ImGuizmo, glm, cgltf, tinyobjloader, Jolt Physics v5.3.0, Box2D).
Projecte dogfood actual: `Projects/Test3D/Test3D.r2dproj`, orientat a construir un mini *Call of Duty Zombies* (estil BO1) senzill en 3D per validar el motor en un cas real i anar integrant millores i features pendents sobre la marxa.

## Regles de Flux de Treball (OBLIGATÒRIES)
1. **No editar fitxers automàticament:** No modifiquis ni creïs arxius de codi pel teu compte (tret que l'usuari ho demani explícitament). Primer planteja **què farem i per què**; un cop acordat el disseny, passa el codi al xat perquè l'usuari l'apliqui manualment.
2. **No fer operacions de Git d'escriptura:** No executis mai `git commit`, `git push`, `git checkout` ni cap comanda que modifiqui el repositori.
3. **No compilar ni generar projectes:** No executis compilacions (MSBuild/Visual Studio) ni `Win-GenProjects.bat`; l'usuari s'encarrega sempre de compilar i provar.

## Regles d'Arquitectura
1. **No trencar el 2D:** `Renderer2D`, `Physics2DSystem`, `Particle2DSystem` i les escenes 2D existents (ex. `Projects/Survivor`) han de continuar funcionant i podent conviure amb el 3D al mateix viewport (compartint `SceneRenderer` HDR FBO, depth buffer, picking `RED_INTEGER` i `PostProcessing`).
2. **Estil del motor:**
   - Mantenir l'abstracció `RendererAPI` / `RenderCommand` / `Texture` / `FrameBuffer` / `Platform/OpenGL/*` (zero OpenGL cru fora de `Platform/OpenGL`).
   - Encapsular llibreries de físiques com a `StaticLib` darrere PIMPL (`Physics2DSystem` amb Box2D i `Physics3DSystem` amb Jolt), sense exposar headers ni DLLs externes als projectes de joc.
   - Mantenir `ImGui` completament exclòs en configuració `Dist` (`R2D_DIST`, `Runic2D-Editor` amb `kind "None"` en `Dist`).
   - Respectar l'organització modular: `Runic2D/Renderer/` separat en `Core/`, `Camera/`, `2D/`, `3D/`, `Pipeline/` i `ComponentRegistry` modularitzat dins `Scene/Components/Registry/`.
   - Seguir el patró ECS (`SystemPhase`, `Scene::Copy`, `SceneSerializer` amb format binari `R2DB4`).
3. **Estat de les fases:**
   - **Fase 1 (COMPLETADA):** `SceneRenderer` HDR compartit + `CullMode`/`DepthFunc`/`SetDepthTest` a `RendererAPI` + `Renderer3D` / `Render3DSystem` bàsic + toggle 2D/3D a `EditorCamera`/`EditorLayer`.
   - **Fase 2 (COMPLETADA):** `Material`, `Mesh`, `ModelImporter` (`.gltf`/`.glb` via `cgltf`, `.obj` via `tinyobjloader`) i càrrega asíncrona amb `BackgroundTaskSystem`.
   - **Fase 3 (COMPLETADA):** PBR Cook-Torrance, UBOs (`binding = 1` càmera, `binding = 2` llums), Shadow Maps (`DEPTH32F` 2048x2048), Skybox (`Procedural` / `EquirectangularHDR`), `Frustum` culling en paral·lel (`JobSystem::Dispatch`), GPU Instancing, buffers persistents (*zero allocations* a `Render3DSystem`) i IBL complet (`TextureCube`, Irradiance, Prefilter, BRDF LUT).
   - **Fase 4 (COMPLETADA):**
     - **Depth Pre-Pass (Z-Prepass)** + `RenderMode` (`Opaque`, `AlphaCutoff`, `Translucent`).
     - **Clustered Forward+** (Compute Shaders + SSBO per a desenes/centenars de llums) + **Cascaded Shadow Maps (CSM)**.
     - **Partícules 3D per GPU** (`Particle3DSystem` amb Compute Shaders; salta execució quan estan aturades i expirades).
     - **Animacions esquelètiques 3D** (`.gltf`/`.glb` amb GPU skinning).
     - **Físiques 3D** (`Physics3DSystem` amb Jolt Physics v5.3.0 `StaticLib`: 32 layers/masks, `Raycast`, `OverlapSphere`, sensors/contactes, interpolació amb `JobSystem`, debug wireframes).
   - **Neteja i Organització (COMPLETADA):**
     - `Box2D` convertit a `StaticLib` i encapsulat a `Physics2DSystem`; `ParticleSystem` → `Particle2DSystem`.
     - `ImGui` tret de `Dist`; `DeserializePrefabToScene` instancia físiques 2D/3D automàticament si hi ha món actiu.
     - `ComponentRegistry` dividit a `Scene/Components/Registry/` i `Renderer/` organitzat en 5 subcarpetes.
   - **Fase 5 — Dogfood 3D (BO1 Zombies) i Backlog (EN CURS / PENDENT):**
     - *Ja integrat en aquesta fase:* `Input` FPS (`SetCursorMode` Locked/Normal + `GetMouseDelta`), scripting C++ a `Projects/Test3D`, controlador FPS amb `JPH::CharacterVirtual`, trets (`Raycast`), IA bàsica de zombis/rondes/HUD 2D, ordenació *back-to-front* per `Translucent`, ombres per `AlphaCutoff`, `SpotLight3DComponent`, caché binària de shaders (`glProgramBinary`), `Animation3DSystem` amb *scratch* `thread_local` + *crossfade* + AABBs dinàmiques + GPU instancing, `MeshCollider3DComponent` (amb selector per nom de submesh), `MaterialOverrides` persistents a `MeshComponent`, `SettingsPanel` per pestanyes amb *tooltips* + `CollapsingHeader`s + toggle `VSync` i `Stats` separats (2D/3D/passades/llums), millores d'Editor (`Delete`/`F`, menú ràpid d'entitats, `ContentBrowser` amb carpetes/auto-refresh/rename/delete, cerca i ordre persistent a Hierarchy, drag&drop ampliat, `Renderer 2D`/`3D`, gizmos clicables de llums/càmeres, frustum real en seleccionar càmera, indicador `*` i escalat DPI d'ImGui), Anti-Aliasing (`None / FXAA / SMAA`), `Enabled` a llums 3D (amb icones atenuades), Multi-SpotLights (`MAX_SPOT_SHADOWS = 4`) i calibratge de distància/fade a Editor, PointLights amb Cubemap Shadows (`MAX_POINT_SHADOWS = 4`) per frustum/distància, Volumetric Light Beams (*half-res* amb blur bilateral), SSAO (*half-res* amb blur bilateral i `Direct Light AO`), Contact Shadows en *screen-space* (amb còpia de depth), `BloomDownsample` configurable (`Full / Half / Quarter`), LOD / *culling* d'actualització d'animacions 3D, `BoneAttachment3DComponent` + `BoneAttachment3DSystem`, hitboxes diferenciades de zombis (`HitboxHead` x5 / `HitboxBody` + partícules de sang), NavMesh 3D (`RecastNavigation` `StaticLib` + `NavMesh3DSystem` + Debug wireframe + IA paral·lela amb `JobSystem` a `Test3D`), diagnòstics de `Dist` (`Runic2D.log`, comprovació OpenGL 4.5+, `premake5` `{MKDIR}`/`dependson` i protecció a `DeserializeBinary`), i compartició de `VAO`s per primitiva `cgltf_mesh` a `ModelImporter`/`Mesh`.
     - *Pendent — Render i Llums:* Calibratge de distàncies d'ombres editor vs joc (si cal), `.r2dmat` compartits (opcional), i Baked Lightmaps / Light Probes (llarg termini).
     - *Pendent — Animacions, Físiques, IA i Assets:* IA d'aggro per so/llanterna a `Test3D`, `CharacterController3D` als zombis (si cal), `Particle2DSystem` en Compute Shaders, renombrar `MovementSystem` → `Movement2DSystem`, precàrrega d'assets + pantalla/barra de càrrega, i compressió GPU (`BC7`/`DXT5`) + mipmap streaming.
     - *Pendent — Editor i Dogfood `Test3D`:* creador/wizard de projectes nous, Undo/Redo (`Ctrl+Z`/`Ctrl+Y`), Dual Viewport (`Scene` vs `Game`), multiselecció a Hierarchy (`Ctrl+Click`/`Shift+Click`), modal "Unsaved Changes", neteja opcional de capçaleres `R2DB` antigues a `SceneSerializer`, i mapa 3D definitiu (`NaveJuanito`) + poliment de `Test3D` (*weapon pullback*, partícules de sang/xispes com `.r2dprefab` carregats un cop, menú d'opcions, rondes/HUD/so).
4. **Idioma:** Respondre sempre en català (els comentaris nous de codi poden ser en català o anglès seguint l'estil existent de l'arxiu).
5. **Premake:** Quan activem scripts C++ a `Test3D`, configurar `activeGame` a `premake5.lua` sense trencar `Projects/Survivor`.