-- Vanir (Editor)
project "Vanir"
	kind "WindowedApp"
	language "C++"
	cppdialect "C++17"
	staticruntime "off"

	targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
	objdir ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")

	pchheader "VanirPCH.h"
	pchsource "VanirPCH.cpp"

	files
	{
		"**.h",
		"**.cpp"
	}
	includedirs
	{
		"../VanaheimEngine",
		"../Game"
	}
	links
	{
		"VanaheimEngine",
		"ReactPhysics3D",
		"Game"
	}
	defines
	{
		"WIN32",
		"_CONSOLE"
	}
	characterset ("MBCS")
	warnings "Extra"
	flags "FatalCompileWarnings"

	filter "system:windows"
		system "windows"
		systemversion "latest"

	filter {}
	includedirs { "%{IncludeDir.IMGUI}" }
	graphicsDependencies()
	filter "configurations:Debug"
		runtime "Debug"
		symbols "on"
		defines { "_DEBUG" }
	filter "configurations:Release"
		runtime "Release"
		optimize "on"
		defines { "NDEBUG" }
	filter {}
