////////////////////////////////////////////////////////////////////////////
//	Module 		: attachable_item.h
//	Created 	: 11.02.2004
//  Modified 	: 11.02.2004
//	Author		: Dmitriy Iassenev
//	Description : Attachable item
////////////////////////////////////////////////////////////////////////////

#pragma once

class CPhysicsShellHolder;
class CInventoryItem;
class CTorch;

class CAttachableItem {
private:
	CInventoryItem				*m_item;
	shared_str					m_bone_name;
	mutable Fmatrix				m_offset;
	u16							m_bone_id;
	bool						m_enabled;
#ifdef DEBUG
	bool						m_valid;
#endif

public:

	Fvector m_offset_position = zero_vel;
	Fvector m_offset_rotation = zero_vel;

	IC							CAttachableItem			();
	virtual						~CAttachableItem		();
	virtual	DLL_Pure			*_construct				();

	virtual CAttachableItem*	cast_attachable_item	()	{ return this; }
	virtual CInventoryItem*		cast_inventory_item		()	{ return nullptr; }
	virtual CTorch*				cast_torch				()  { return nullptr; }

	virtual	void				reload					(const char* section);
	virtual void				OnH_A_Chield			();
	virtual void				OnH_A_Independent		();
	virtual void				renderable_Render		();
	virtual bool				can_be_attached			() const;
			bool				load_attach_position	(const char* section);
	virtual	void				afterAttach				();
	virtual	void				afterDetach				();
	IC		CInventoryItem		&item					() const;
			CPhysicsShellHolder	&object					() const;
	IC		shared_str			bone_name				() const;
	IC		u16					bone_id					() const;
	IC		void				set_bone_name			(const shared_str& bone_name);
	IC		void				set_bone_id				(u16 bone_id);
	IC		const Fmatrix		&offset					() const;
	IC		bool				enabled					() const;
	virtual	void				enable					(bool value);
protected:
	virtual bool		use_parent_ai_locations	() const
	{
		return !enabled();
	}
public:
#ifndef MASTER_GOLD
	static CAttachableItem		*m_dbgItem;
	static Fvector				get_angle_offset		()	{VERIFY(m_dbgItem);Fvector v; m_dbgItem->m_offset.getHPB(v); return v;};
	static Fvector				get_pos_offset			()	{VERIFY(m_dbgItem);return m_dbgItem->m_offset.c;};
	static	void				set_angle_offset		(Fvector val){Fvector c = get_pos_offset(); m_dbgItem->m_offset.setHPB(VPUSH(val));m_dbgItem->m_offset.c=c; }

	static	void				rot						(int axis, float val){Fvector v = get_angle_offset(); v[axis]+=val;set_angle_offset(v);}	
	static	void				rot_dx					(float val){Fvector v = get_angle_offset(); v.x +=val;set_angle_offset(v);}	
	static	void				rot_dy					(float val){Fvector v = get_angle_offset(); v.y +=val;set_angle_offset(v);}	
	static	void				rot_dz					(float val){Fvector v = get_angle_offset(); v.z +=val;set_angle_offset(v);}	

	static	void				mov						(int axis, float val){Fvector c = get_pos_offset(); c[axis]+=val; m_dbgItem->m_offset.c=c;}	
	static	void				mov_dx					(float val){Fvector c = get_pos_offset(); c.x +=val; m_dbgItem->m_offset.c=c;}	
	static	void				mov_dy					(float val){Fvector c = get_pos_offset(); c.y +=val; m_dbgItem->m_offset.c=c;}	
	static	void				mov_dz					(float val){Fvector c = get_pos_offset(); c.z +=val; m_dbgItem->m_offset.c=c;}	
#endif
};

////////////////////////////////////////////////////////////////////////////
//	Module 		: attachable_item.h
//	Created 	: 11.02.2004
//  Modified 	: 11.02.2004
//	Author		: Dmitriy Iassenev
//	Description : Attachable item inline functions
////////////////////////////////////////////////////////////////////////////


IC CAttachableItem::CAttachableItem()
{
	m_item = 0;
	m_offset.identity();
	m_bone_name = "";
	m_enabled = true;
#ifdef DEBUG
	m_valid = false;
#endif
}

IC shared_str CAttachableItem::bone_name() const
{
	VERIFY(m_valid);
	return (m_bone_name);
}

IC const Fmatrix& CAttachableItem::offset() const
{
	VERIFY(m_valid);
	m_offset.setHPB(VPUSH(m_offset_rotation));
	m_offset.translate_over(m_offset_position);
	return m_offset;
}

IC u16 CAttachableItem::bone_id() const
{
	VERIFY(m_valid);
	return (m_bone_id);
}

IC void CAttachableItem::set_bone_id(u16 bone_id)
{
	VERIFY(m_valid);
	m_bone_id = bone_id;
}

IC void CAttachableItem::set_bone_name(const shared_str& bone_name)
{
	VERIFY(m_valid);
	m_bone_name = bone_name;
}

IC bool CAttachableItem::enabled() const
{
	return (m_enabled);
}

IC CInventoryItem& CAttachableItem::item() const
{
	VERIFY(m_item);
	return (*m_item);
}