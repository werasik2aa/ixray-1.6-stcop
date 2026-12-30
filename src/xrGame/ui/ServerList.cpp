#include "StdAfx.h"
#include "ServerList.h"
#include "../../xrUI/UIXmlInit.h"

void CServerList::InitFromXml(CUIXml& xml, const char* path)
{
    CUIXmlInit::InitWindow(xml, path, 0, this);
}
