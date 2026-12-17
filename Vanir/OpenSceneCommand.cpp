#include "VanirPCH.h"
#include "OpenSceneCommand.h"

#include "EditorSession.h"
#include "InspectorUI.h"
#include "Vanir.h"

OpenSceneCommand::OpenSceneCommand()
				 : m_Path("")
{}

void OpenSceneCommand::Execute()
{
	OpenScene();
}
void OpenSceneCommand::OpenScene()
{
	const auto requested = m_Path;
    m_Path.clear();
    if (!requested.empty() && _wcsicmp(requested.extension().c_str(), L".Vanaheim")!=0) return;
    const std::string filePath = requested.empty() ?
        WindowsUtils::FileDialogs::OpenFile("Vanaheim Scene (*.Vanaheim)\0*.Vanaheim\0") : requested.string();

    if(!filePath.empty() && EditorSession::Get().Confirm())EditorSession::Get().Load(filePath);
}
