project "Box2D"
    location (EngineRoot .. "/Runic2D/vendor/Box2D")
    kind "StaticLib"
    language "C"
    cdialect "C17"
    staticruntime "off"

    targetdir ((EngineRoot .. "/bin/") .. outputdir .. "/%{prj.name}")
    objdir ((EngineRoot .. "/bin-int/") .. outputdir .. "/%{prj.name}")

    files
    {
        "%{prj.location}/src/**.c",
        "%{prj.location}/src/**.h",
        "%{prj.location}/include/**.h"
    }

    includedirs
    {
        "%{prj.location}/include",
        "%{prj.location}/src"
    }

    defines
    {
        "B2_USE_DEFAULT_ALLOCATOR",
        "_CRT_SECURE_NO_WARNINGS"
    }

    filter "system:windows"
        systemversion "latest"

    filter "configurations:Debug"
        runtime "Debug"
        symbols "on"

    filter "configurations:Release"
        runtime "Release"
        optimize "on"

    filter "configurations:Dist"
        runtime "Release"
        optimize "on"