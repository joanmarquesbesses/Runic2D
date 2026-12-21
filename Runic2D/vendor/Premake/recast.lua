project "RecastNavigation"
	location (EngineRoot .. "/Runic2D/vendor/RecastNavigation")
	kind "StaticLib"
	language "C++"
	cppdialect "C++20"
	staticruntime "off"

	targetdir ("%{prj.location}/bin/" .. outputdir .. "/%{prj.name}")
	objdir ("%{prj.location}/bin-int/" .. outputdir .. "/%{prj.name}")

	files
	{
		"%{prj.location}/Recast/Include/**.h",
		"%{prj.location}/Recast/Source/**.cpp",
		"%{prj.location}/Detour/Include/**.h",
		"%{prj.location}/Detour/Source/**.cpp"
	}

	includedirs
	{
		"%{prj.location}/Recast/Include",
		"%{prj.location}/Detour/Include"
	}

	defines
	{
		"_CRT_SECURE_NO_WARNINGS"
	}

	filter "system:windows"
		systemversion "latest"
		buildoptions { "/utf-8" }

	filter "configurations:Debug"
		runtime "Debug"
		symbols "on"

	filter "configurations:Release"
		runtime "Release"
		optimize "on"

	filter "configurations:Dist"
		runtime "Release"
		optimize "on"