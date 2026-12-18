IncludeDir = {}
IncludeDir["VLD"] = "%{wks.location}/Libs/Visual Leak Detector/include"
IncludeDir["DXTEX"] = "%{wks.location}/Libs/DX_Tex/include"
IncludeDir["DXERROR"] = "%{wks.location}/Libs/DX_Error/include"
IncludeDir["DXEFFECTS"] = "%{wks.location}/Libs/DX_Effects11/include"
IncludeDir["IMGUI"] = "%{wks.location}/Libs/IMGUI"
IncludeDir["yaml_cpp"] = "%{wks.location}/Libs/yaml_cpp/include"

LibraryDir = {}
LibraryDir["VLD32"] = "%{wks.location}/Libs/Visual Leak Detector/lib/Win32"
LibraryDir["VLD64"] = "%{wks.location}/Libs/Visual Leak Detector/lib/Win64"
LibraryDir["DXTEX"] = "%{wks.location}/Libs/DX_Tex/lib"
LibraryDir["DXERROR"] = "%{wks.location}/Libs/DX_Error/lib"
LibraryDir["DXEFFECTS"] = "%{wks.location}/Libs/DX_Effects11/lib"

-- Use a matching header/library pair on every project, including the PCHs.
function graphicsDependencies()
	filter "platforms:x64"
		includedirs { "%{wks.location}/.deps/DirectXTex/DirectXTex", "%{wks.location}/.deps/FX11/inc" }
		libdirs {
			"%{wks.location}/.deps/DirectXTex-build/lib/%{cfg.buildcfg}",
			"%{wks.location}/.deps/FX11-build/lib/%{cfg.buildcfg}"
		}
		links { "DirectXTex", "Effects11", "windowscodecs" }
	filter "platforms:Win32"
		includedirs { "%{IncludeDir.DXTEX}", "%{IncludeDir.DXEFFECTS}" }
		libdirs { "%{LibraryDir.DXTEX}", "%{LibraryDir.DXEFFECTS}" }
	filter { "platforms:Win32", "configurations:Debug" }
		includedirs { "%{IncludeDir.DXERROR}", "%{IncludeDir.VLD}" }
		libdirs { "%{LibraryDir.VLD32}", "%{LibraryDir.DXERROR}" }
		links { "DxTex_vc14_Debug", "DxEffects11_vc14_Debug", "vld", "DX_Error" }
	filter { "platforms:Win32", "configurations:Release" }
		links { "DxTex_vc14_Release", "DxEffects11_vc14_Release" }
	filter {}
end
