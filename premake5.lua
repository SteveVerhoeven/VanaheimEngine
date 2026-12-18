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

group "Dependencies"
	include "Libs/IMGUI"
	include "Libs/Premake"
	include "Libs/yaml_cpp"
group ""

include "VanaheimEngine"
include "Game"
include "Vanir"