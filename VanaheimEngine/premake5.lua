-- Engine
project "VanaheimEngine"
    prebuildcommands { '"$(SolutionDir)Libs\\Premake\\premake5.exe" --file="$(SolutionDir)scripts\\components.lua" components' }
	kind "StaticLib"
	language "C++"
	cppdialect "C++17"
	staticruntime "off"

	targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
	objdir ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")
	
	pchheader "VanaheimPCH.h"
	pchsource "VanaheimPCH.cpp"
	
	files
	{
		"**.h",
		"**.cpp"
	}
	includedirs
	{}
	libdirs
	{}
	links
	{}
	defines
	{
		"WIN32",
		"_CONSOLE"
	}
	characterset ("MBCS")
	warnings "Extra"
	flags 
	{
		"FatalCompileWarnings", "NoPCH"
	}
	
	filter "files:Libs/IMGUI/**.cpp"
	flags { "NoPCH" }
	
	filter "system:windows"
		system "windows"
		systemversion "latest"
		defines
		{
			"WIN32",
			"_CONSOLE"
		}

	filter {}
	includedirs { "%{IncludeDir.IMGUI}", "%{IncludeDir.yaml_cpp}" }
	includedirs { "../.deps/physics-compat", "../.deps/reactphysics3d/include" }
	links { "IMGUI", "yaml-cpp", "ReactPhysics3D" }
	graphicsDependencies()
	filter "action:vs*"
		buildoptions { "/MP2" }
	filter "configurations:Debug"
		runtime "Debug"
		symbols "on"
		defines { "_DEBUG" }
	filter "configurations:Release"
		runtime "Release"
		optimize "on"
		defines { "NDEBUG" }
	filter {}
