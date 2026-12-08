# Runic3D — Context i Normes del Projecte

## Descripció
Branca de desenvolupament 3D del motor `Runic2D` (C++20, OpenGL, EnTT ECS, Premake5, GLFW, Glad, ImGui, ImGuizmo, glm).
Projecte de proves actual: `Projects/Test3D/Test3D.r2dproj` (obert manualment des de `Runic2D-Editor`; sense DLL de scripts de moment).

## Regles de Flux de Treball (OBLIGATÒRIES)
1. **No editar fitxers automàticament:** No modifiquis ni creïs arxius de codi pel teu compte (tret que l'usuari ho demani explícitament). Primer planteja **què farem i per què**; un cop acordat el disseny, passa el codi al xat perquè l'usuari l'apliqui manualment.
2. **No fer operacions de Git d'escriptura:** No executis mai `git commit`, `git push`, `git checkout` ni cap comanda que modifiqui el repositori.
3. **No compilar ni generar projectes:** No executis compilacions (MSBuild/Visual Studio) ni `Win-GenProjects.bat`; l'usuari s'encarrega sempre de compilar i provar.

## Regles d'Arquitectura
1. **No trencar el 2D:** `Renderer2D` i les escenes 2D existents han de continuar funcionant i podent conviure amb el 3D al mateix viewport (compartint HDR framebuffer, depth buffer, picking `RED_INTEGER` i `PostProcessing`).
2. **Estil del motor:** Mantenir l'abstracció `RendererAPI` / `RenderCommand` / `Platform/OpenGL/*` i el patró de sistemes ECS (`SystemPhase::Render`, `ComponentRegistry`, `Scene::Copy`, `SceneSerializer`).
3. **Treball incremental (Forward primer):**
   - Fase 1: Flux HDR compartit + `SetCullMode` / `SetDepthFunc` a `RendererAPI` + `Renderer3D` bàsic (cub procedural + picking `EntityID`) + toggle 2D/3D a `EditorCamera`/`EditorLayer`.
   - Fase 2: `Mesh`, carregador de models (`.gltf`/`.obj`), `Material` i càrrega asíncrona amb `BackgroundTaskSystem`.
   - Fase 3: PBR, `UniformBuffer` per llums, Shadow Maps, Skybox, Frustum Culling (`JobSystem::Dispatch`) i GPU Instancing.
   - Fase 4 (futura): Clustered Forward+ / Deferred, partícules amb Compute Shaders, físiques 3D.
4. **Idioma:** Respondre sempre en català (els comentaris nous de codi poden ser en català o anglès seguint l'estil existent de l'arxiu).
5. **Premake:** No tocar `premake5.lua` per a `Test3D` a menys que s'afegeixin scripts C++ propis.
