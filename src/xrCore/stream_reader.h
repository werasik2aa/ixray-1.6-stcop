#pragma once

class XRCORE_API CStreamReader :
    public IReaderBase
{
private:
    FileHandle m_file_mapping_handle;
    intptr_t m_start_offset;
    intptr_t m_file_size;
    intptr_t m_archive_size;
    intptr_t m_window_size;

private:
    intptr_t m_current_offset_from_start;
    intptr_t m_current_window_size;
    u8* m_current_map_view_of_file;
    u8* m_start_pointer;
    u8* m_current_pointer;

private:
    void map(const intptr_t& new_offset);
    IC void unmap();
    IC void remap(const intptr_t& new_offset);

private:
    // should not be called
    IC CStreamReader(const CStreamReader& object);
    IC CStreamReader& operator= (const CStreamReader&);

public:
    IC CStreamReader();

public:
    virtual void construct(
        const FileHandle& file_mapping_handle,
        const intptr_t start_offset,
        const intptr_t file_size,
        const intptr_t archive_size,
        const intptr_t window_size
    );
    virtual void destroy();

public:
    IC const FileHandle& file_mapping_handle() const;

    IC intptr_t elapsed() const override;
    IC intptr_t length() const override;
    IC void seek(intptr_t offset) override;
    IC intptr_t tell() const override;

    IC void close();

    void advance(intptr_t offset) override;
    void r(void* buffer, intptr_t buffer_size) override;
    CStreamReader* open_chunk(u32 chunk_id);

    // Use separate open_chunk with IReaderBase return to not break whole engine. But should be changed...
    virtual IReaderBase* open_chunk_base(u32 chunk_id) override {return open_chunk(chunk_id);}

    intptr_t find_chunk(u32 ID, bool* bCompressed = nullptr) override;

public:
    void r_stringZ(shared_str& dest);
private:
    typedef IReaderBase inherited;
};

IC CStreamReader::CStreamReader()
{
    m_window_size = 0;
    m_current_map_view_of_file = nullptr;
    m_current_offset_from_start = 0;
    m_current_pointer = nullptr;
    m_current_window_size = 0;
    m_file_mapping_handle = 0;
    m_file_size = 0;
    m_start_offset = 0;
    m_start_pointer = nullptr;
    m_archive_size = 0;
}

IC CStreamReader::CStreamReader(const CStreamReader& object) :
    m_start_offset(object.m_start_offset),
    m_file_size(object.m_file_size),
    m_archive_size(object.m_archive_size),
    m_window_size(object.m_window_size)
{
    // should be never called
}

IC CStreamReader& CStreamReader::operator=(const CStreamReader&)
{
    // should be never called
    return (*this);
}

IC const FileHandle& CStreamReader::file_mapping_handle() const
{
    return (m_file_mapping_handle);
}

IC void CStreamReader::unmap()
{
    Platform::UnmapFile(m_current_map_view_of_file, m_current_window_size);
}

IC void CStreamReader::remap(const intptr_t& new_offset)
{
    unmap();
    map(new_offset);
}

IC intptr_t CStreamReader::elapsed() const
{
    size_t offset_from_file_start = tell();
    VERIFY(m_file_size >= offset_from_file_start);
    return m_file_size - offset_from_file_start;
}

IC intptr_t CStreamReader::length() const
{
    return (m_file_size);
}

IC void CStreamReader::seek(intptr_t offset)
{
    advance(offset - tell());
}

IC intptr_t CStreamReader::tell() const
{
    VERIFY(m_current_pointer >= m_start_pointer);
    VERIFY(u32(m_current_pointer - m_start_pointer) <= m_current_window_size);
    return u32(m_current_offset_from_start + (m_current_pointer - m_start_pointer));
}

IC void CStreamReader::close()
{
    destroy();
    CStreamReader* self = this;
    xr_delete(self);
}