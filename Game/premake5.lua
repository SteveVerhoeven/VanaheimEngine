-- Game
project "Game"
	kind "StaticLib"
	language "C++"
	cppdialect "C++17"
	staticruntime "off"

	targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
	objdir ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")

	pchheader "GamePCH.h"
	pchsource "GamePCH.cpp"

	files
	{
		"**.h",
		"**.cpp"
	}
	includedirs
	{
		"../VanaheimEngine"
	}
	links
	{
		"VanaheimEngine"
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
