#include "VanirPCH.h"
#include "SaveSceneCommand.h"

#include <SceneSerializer.h>

void SaveSceneCommand::Execute()
{
	SaveScene();
}
void SaveSceneCommand::SaveScene()
{
	const std::string filePath{ WindowsUtils::FileDialogs::SaveFile("Vanaheim Scene (*.Vanaheim)\0*.Vanaheim\0") };

	if (!filePath.empty())
	{
		SceneSerializer serializer{};
		if (!serializer.Serialize(filePath, Locator::GetSceneManagerService()->GetActiveGameScene()))
            MessageBoxA(nullptr, "Unable to save the scene. Check the destination and material types.", "Vanir", MB_OK | MB_ICONERROR);
	}
}