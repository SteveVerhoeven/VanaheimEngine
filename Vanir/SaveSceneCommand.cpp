#include "VanirPCH.h"
#include "SaveSceneCommand.h"

#include "EditorSession.h"

void SaveSceneCommand::Execute()
{
	SaveScene();
}
void SaveSceneCommand::SaveScene()
{
    EditorSession::Get().Save();
}
