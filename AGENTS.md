# Runic3D — Context i Normes del Projecte

## Descripció
Branca de desenvolupament 3D del motor `Runic2D` (C++20, OpenGL 4.5, EnTT ECS, Premake5, GLFW, Glad, ImGui, ImGuizmo, glm, cgltf, tinyobjloader).
Projecte de proves actual: `Projects/Test3D/Test3D.r2dproj` (obert manualment des de `Runic2D-Editor`; sense DLL de scripts de moment).

## Regles de Flux de Treball (OBLIGATÒRIES)
1. **No editar fitxers automàticament:** No modifiquis ni creïs arxius de codi pel teu compte (tret que l'usuari ho demani explícitament). Primer planteja **què farem i per què**; un cop acordat el disseny, passa el codi al xat perquè l'usuari l'apliqui manualment.
2. **No fer operacions de Git d'escriptura:** No executis mai `git commit`, `git push`, `git checkout` ni cap comanda que modifiqui el repositori.
3. **No compilar ni generar projectes:** No executis compilacions (MSBuild/Visual Studio) ni `Win-GenProjects.bat`; l'usuari s'encarrega sempre de compilar i provar.

## Regles d'Arquitectura
1. **No trencar el 2D:** `Renderer2D` i les escenes 2D existents (ex. `Projects/Survivor`) han de continuar funcionant i podent conviure amb el 3D al mateix viewport (compartint `SceneRenderer` HDR FBO, depth buffer, picking `RED_INTEGER` i `PostProcessing`).
2. **Estil del motor:** Mantenir l'abstracció `RendererAPI` / `RenderCommand` / `Texture` / `FrameBuffer` / `Platform/OpenGL/*` (zero OpenGL cru fora de `Platform/OpenGL`) i el patró de sistemes ECS (`SystemPhase::Render`, `ComponentRegistry`, `Scene::Copy`, `SceneSerializer` amb format binari `R2DB4`).
3. **Estat de les fases:**
   - **Fase 1 (COMPLETADA):** `SceneRenderer` HDR compartit + `CullMode`/`DepthFunc`/`SetDepthTest` a `RendererAPI` + `Renderer3D` / `Render3DSystem` bàsic + toggle 2D/3D a `EditorCamera`/`EditorLayer`.
   - **Fase 2 (COMPLETADA):** `Material`, `Mesh`, `ModelImporter` (`.gltf`/`.glb` via `cgltf`, `.obj` via `tinyobjloader`) i càrrega asíncrona amb `BackgroundTaskSystem`.
   - **Fase 3 (COMPLETADA):** PBR Cook-Torrance, UBOs (`binding = 1` càmera, `binding = 2` llums), Shadow Maps (`DEPTH32F` 2048x2048), Skybox (`Procedural` / `EquirectangularHDR`), `Frustum` culling en paral·lel (`JobSystem::Dispatch`), GPU Instancing (`InstanceDivisor`), buffers persistents (*zero allocations* a `Render3DSystem`) i IBL complet (`TextureCube`, Irradiance, Prefilter, BRDF LUT).
   - **Fase 4 i Backlog (PENDENTS):**
     - Calibració de distàncies d'ombres càmera editor vs joc + **Cascaded Shadow Maps (CSM)**.
     - **Clustered Forward+** (Compute Shaders + SSBO per a desenes/centenars de llums) + **Depth Pre-Pass (Z-Prepass)** i futur **MultiDrawIndirect**.
     - Animacions esquelètiques (`.gltf`/`.glb`), Físiques 3D (Jolt Physics), Partícules 3D per GPU (Compute Shaders).
     - Rework de `SettingsPanel` per capes/pestanyes amb tooltips + Caché binària de shaders (`glProgramBinary`).
4. **Idioma:** Respondre sempre en català (els comentaris nous de codi poden ser en català o anglès seguint l'estil existent de l'arxiu).
5. **Premake:** No tocar `premake5.lua` per a `Test3D` a menys que s'afegeixin scripts C++ propis.