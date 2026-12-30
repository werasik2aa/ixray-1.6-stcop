#pragma once

#include "UIWindow.h"
#include "UIScrollBar.h"
#include "UIListItem.h"
#include "../../xrScripts/script_export_space.h"

#define DEFAULT_ITEM_HEIGHT 30

using LIST_ITEM_LIST = xr_list<CUIListItem*>;
using LIST_ITEM_LIST_it = LIST_ITEM_LIST::iterator;
class CUIScrollBar;
class CUIFrameLineWnd;

class UI_API CUIListWnd : public CUIWindow
{
private:
    typedef CUIWindow inherited;
    friend class CUIGameLog;

    shared_str m_scrollbar_profile;
    void DrawActiveBackFrame(const Frect& rect, CUIListItem* itm);
public:
    CUIListWnd();
    virtual ~CUIListWnd();

    void InitListWnd(Fvector2 pos, Fvector2 size, float item_height);

    virtual bool OnMouseAction(float x, float y, EUIMessages mouse_action);
    virtual bool OnKeyboardAction(int dik, EUIMessages keyboard_action);

    virtual void SendMessage(CUIWindow* pWnd, s16 msg, void* pData);
    virtual void Draw();
    virtual void Update();
    virtual void DetachChild(CUIWindow* pChild);
    void SetScrollBarProfile(const char* profile) { m_scrollbar_profile = profile; }
    CUIScrollBar* ScrollBar() { return m_ScrollBar; }
    bool ReinitScrollBar();

    // Добавление элементов в листбокс
    template <class Element>
    bool AddItem(const char* str, const float shift = 0.0f, void* pData = NULL,
                 int value = 0, int insertBeforeIdx = -1);

    virtual bool AddItem_script(CUIListItem* item);

    template <class Element>
    bool AddItem(Element* pItem, int insertBeforeIdx = -1);

    void RemoveItem(int index);
    void RemoveAll();
    //находит первый элемент с заданной pData, иначе -1
    int FindItem(void* pData);
    int FindItemWithValue(int iValue);
    CUIListItem* GetItem(int index);
    // Получить индекс элемента по адресу. Либо -1 если нет такого
    int GetItemPos(CUIListItem* pItem);

    void SetItemWidth(float iItemWidth);
    float GetItemWidth() { return m_iItemWidth; }

    void SetItemHeight(float iItemHeight);
    float GetItemHeight() { return m_iItemHeight; }
    virtual void SetHeight(float height);

    void SetAlwaysShowScroll(bool flag = true) { m_bAlwaysShowScroll = flag; }
    void EnableAlwaysShowScroll(bool flag) { m_bAlwaysShowScroll_enable = flag; }

    bool NextItem(bool selectOnly = false, bool loop = false);
    bool PrevItem(bool selectOnly = false, bool loop = false);

    int GetItemsCount() { return m_ItemList.size(); }

    //подготовить все элементы заново
    void Reset();

    void EnableScrollBar(bool enable);
    bool IsScrollBarEnabled();
    void UpdateScrollBar();

    void ScrollToBegin();
    void ScrollToEnd();
    void ScrollToPos(int position);
    void ScrollToSelection();

    IC bool IsActiveBackgroundEnabled() { return m_bActiveBackground; }
    void EnableActiveBackground(bool enable);

    virtual void SetWidth(float width);

    void SetTextColor(u32 color) { m_dwFontColor = color; }
    u32 GetTextColor() { return m_dwFontColor; }
    void SetFont(CGameFont* pFont);
    CGameFont* GetFont();

    //делает активными (как кнопки) элементы списка
    void ActivateList(bool activity);
    bool IsListActive() { return m_bListActivity; }

    void SetVertFlip(bool vert_flip) { m_bVertFlip = vert_flip; }
    bool GetVertFlip() { return m_bVertFlip; }

    // Принудительная установка фокуса
    void SetFocusedItem(int iNewFocusedItem);
    int GetFocusedItem() { return m_iFocusedItem; }
    int GetSelectedItem() { return m_iSelectedItem; }
    void SetSelectedItem(int sel) { m_iSelectedItem = sel; }
    void ShowSelectedItem(bool show = true);

    void ResetFocusCapture() { m_bForceFocusedItem = false; }

    int GetListPosition() const { return m_iFirstShownIndex; }

    virtual CUIWindow* ui_cast_window() { return this; }
    virtual CUIListWnd* ui_cast_list() { return this; }

protected:
    void create_active_back();
    void destroy_active_back();

    CUIScrollBar* m_ScrollBar;
    CGameFont* m_pFont;

    bool _initListScrollBar(Fvector2 size);
    void SyncScrollRangeFromItems();
    void UpdateScrollBarVisibility();

    //обновления елементов списка, вызвается
    //если произошли изменения
    void UpdateList();

    //список элементов листа
    LIST_ITEM_LIST m_ItemList;

    //размеры элемента списка
    float m_iItemHeight;
    float m_iItemWidth;

    //количество рядов для элементов
    int m_iRowNum;

    //индекс первого показанного элемента
    int m_iFirstShownIndex;

    //элемент над которым курсор в данный момент или -1, если такого нет
    int m_iFocusedItem;
    int m_iFocusedItemGroupID;
    int m_iSelectedItem;
    int m_iSelectedItemGroupID;

    bool m_bShowSelectedItem;
    bool m_bAlwaysShowScroll_enable;
    bool m_bAlwaysShowScroll;
    bool m_bActiveBackground;
    // Если хотим принудительно выставлять фокус, то поднять этот флаг
    bool m_bForceFocusedItem;

    //подсветка активного элемента
    CUIFrameLineWnd* m_ActiveBackgroundFrame;

    //текущий цвет текста
    u32 m_dwFontColor;
    bool m_bListActivity;

    //переворот списка по вертикали
    bool m_bVertFlip;

    // Признак того, что мышь подвинули
    bool m_bUpdateMouseMove;

    // Текущий уникальный идентификатор
    int m_iLastUniqueID;

    DECLARE_SCRIPT_REGISTER_FUNCTION
};

//=============================================================================
//  Filename:   UIListWnd.h
//	Created by Roman E. Marchenko, vortex@gsc-game.kiev.ua
//	Copyright 2004. GSC Game World
//	---------------------------------------------------------------------------
//  Реализация темплейтовых функций листбокса
//=============================================================================

template <class Element>
bool CUIListWnd::AddItem(const char* str, const float shift, void* pData,
                         int value, int insertBeforeIdx)
{
    //создать новый элемент и добавить его в список
    Element* pItem = nullptr;
    pItem = new Element();

    VERIFY(pItem);

    pItem->Init(str, shift, m_bVertFlip
                                ? GetHeight() - GetItemsCount() * m_iItemHeight - m_iItemHeight
                                : GetItemsCount() * m_iItemHeight,
                m_iItemWidth, m_iItemHeight);

    pItem->SetData(pData);
    pItem->SetValue(value);
    pItem->SetTextColor(m_dwFontColor);

    return AddItem<Element>(pItem, insertBeforeIdx);
}


template <class Element>
bool CUIListWnd::AddItem(Element* pItem, int insertBeforeIdx)
{
    AttachChild(pItem);

    pItem->InitListItem(Fvector2().set(pItem->GetWndRect().left,
                                       m_bVertFlip
                                           ? GetHeight() - GetItemsCount() * m_iItemHeight - m_iItemHeight
                                           : GetItemsCount() * m_iItemHeight),
                        Fvector2().set(m_iItemWidth, m_iItemHeight));


    //добавление в конец или начало списка
    if (-1 == insertBeforeIdx)
    {
        m_ItemList.push_back(pItem);
        pItem->SetIndex(m_ItemList.size() - 1);
    }
    else
    {
        //изменить значения индексов уже добавленых элементов
        if (!m_ItemList.empty())
            R_ASSERT(static_cast<u32>(insertBeforeIdx) <= m_ItemList.size());

        LIST_ITEM_LIST_it it2 = m_ItemList.begin();
        std::advance(it2, insertBeforeIdx);
        for (LIST_ITEM_LIST_it it = it2; m_ItemList.end() != it; ++it)
        {
            (*it)->SetIndex((*it)->GetIndex() + 1);
        }
        m_ItemList.insert(it2, pItem);
        pItem->SetIndex(insertBeforeIdx);
    }

    UpdateList();

    SyncScrollRangeFromItems();
    UpdateScrollBar();

    return true;
}
