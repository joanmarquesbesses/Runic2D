project "Jolt"
	location (EngineRoot .. "/Runic2D/vendor/JoltPhysics")
	kind "StaticLib"
	language "C++"
	cppdialect "C++20"
	staticruntime "off"

	targetdir ("%{prj.location}/bin/" .. outputdir .. "/%{prj.name}")
	objdir ("%{prj.location}/bin-int/" .. outputdir .. "/%{prj.name}")

	files
	{
		"%{prj.location}/Jolt/**.h",
		"%{prj.location}/Jolt/**.inl",
		"%{prj.location}/Jolt/**.cpp"
	}

	includedirs
	{
		"%{prj.location}"
	}

	defines
	{
		"JPH_OBJECT_STREAM"
	}

	filter "system:windows"
		systemversion "latest"
		buildoptions { "/utf-8", "/bigobj" }

	filter "configurations:Debug"
		runtime "Debug"
		symbols "on"
		defines { "JPH_ENABLE_ASSERTS" }

	filter "configurations:Release"
		runtime "Release"
		optimize "on"

	filter "configurations:Dist"
		runtime "Release"
		optimize "on"