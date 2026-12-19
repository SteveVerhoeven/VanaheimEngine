project "Coldwatch"
    kind "WindowedApp"
    language "C++"
    cppdialect "C++17"
    staticruntime "off"
    targetdir ("%{wks.location}/bin/" .. outputdir .. "/%{prj.name}")
    objdir ("%{wks.location}/bin-int/" .. outputdir .. "/%{prj.name}")
    files { "Main.cpp" }
    includedirs { "../VanaheimEngine", "../Game", "%{IncludeDir.IMGUI}" }
    links { "VanaheimEngine", "ReactPhysics3D", "IMGUI", "yaml-cpp" }
    defines { "WIN32" }
    characterset "MBCS"
    warnings "Extra"
    flags "FatalCompileWarnings"
    systemversion "latest"
    graphicsDependencies()
    filter "platforms:Win32"
        kind "None"
        removefiles { "Main.cpp" }
    filter "configurations:Debug"
        runtime "Debug"
        symbols "on"
        defines { "_DEBUG" }
    filter "configurations:Release"
        runtime "Release"
        optimize "on"
        defines { "NDEBUG" }
    filter {}
