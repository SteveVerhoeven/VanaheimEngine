include "Dependencies.lua"

workspace "VanaheimEngine"
	platforms { "Win32", "x64" }
	filter "platforms:Win32"
		architecture "x86"
	filter "platforms:x64"
		architecture "x86_64"
	filter {}
	startproject "Vanir"
	system "windows"
	
	configurations
	{
		"Debug",
		"Release"
	}
	defines
	{
		"_CRT_SECURE_NO_WARNINGS"
	}
	
outputdir = "%{cfg.buildcfg}-%{cfg.system}.%{cfg.architecture}"

if not os.isfile(".deps/reactphysics3d/include/reactphysics3d/reactphysics3d.h") then
    error("Run scripts/Fetch-Physics.ps1 before generating the solution.")
end

group "Dependencies"
    project "ReactPhysics3D"
        kind "StaticLib"
        language "C++"
        cppdialect "C++17"
        staticruntime "off"
        systemversion "latest"
        targetdir ("bin/" .. outputdir .. "/%{prj.name}")
        objdir ("bin-int/" .. outputdir .. "/%{prj.name}")
        files { ".deps/reactphysics3d/src/**.cpp" }
        includedirs { ".deps/reactphysics3d/include" }
        filter "action:vs*"
            -- The upstream logger uses std::chrono without including the header.
            buildoptions { "/MP2", "/FIchrono" }
        filter "configurations:Debug"
            runtime "Debug"
            symbols "on"
            defines { "_DEBUG" }
        filter "configurations:Release"
            runtime "Release"
            optimize "on"
            defines { "NDEBUG" }
        filter {}

	include "Libs/IMGUI"
	include "Libs/Premake"
	include "Libs/yaml_cpp"
group ""

include "VanaheimEngine"
include "Game"
include "Vanir"