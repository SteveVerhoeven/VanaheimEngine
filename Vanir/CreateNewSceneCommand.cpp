#include "VanirPCH.h"
#include "CreateNewSceneCommand.h"
#include "EditorSession.h"

CreateNewSceneCommand::CreateNewSceneCommand(HierarchyUI* pHierarchyUI, InspectorUI* pInspectorUI)
					  : m_pHierarchyUI(pHierarchyUI)
					  , m_pInspectorUI(pInspectorUI)
{}

void CreateNewSceneCommand::Execute()
{
	CreateNewScene();
}
void CreateNewSceneCommand::CreateNewScene()
{
    EditorSession::Get().OpenTab();
}
