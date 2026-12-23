#include "MemoryArena.h"
#ifdef _WIN32
#include <windows.h>
#endif

#ifdef __APPLE__ // apple
#define _SILENCE_ALL_CXX17_DEPRECATION_WARNINGS
#include <sys/mman.h>
#include <codecvt>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <mach-o/dyld.h>
#include <libgen.h>
#endif



//TODO JS: also todo move this file stuff

#ifdef __APPLE__
platform_char exe_path_memory[PATH_MAX];
platform_char* exe_path;
bool exe_path_initialized = false;
platform_char* get_exe_path()
{
    if (exe_path_initialized)
    {
        return exe_path;
    }
    else
    {
        if (!exe_path_initialized)
        {
            char local_exe_path[PATH_MAX];
            uint32_t bufsize = sizeof(local_exe_path);
            // 1. Get the path of the executable
            if (_NSGetExecutablePath(local_exe_path, &bufsize) != 0) {
                printf("Buffer too small; need %u bytes\n", bufsize);
                assert(false);
            }
            
            // 2. Resolve to absolute path
            realpath(local_exe_path, exe_path_memory);
            printf("path path path \n %s \n", exe_path_memory);
            
            // 3. Extract the directory (strip the executable file name)
            platform_char *dir = dirname(exe_path_memory);
            exe_path =  dir;
        }
        
        exe_path_initialized = true;
    }
    return exe_path;
}

#endif 
MemoryArena::Allocator::~Allocator()
{
	assert(base != nullptr);
#ifdef _WIN32
    VirtualFree(base, 0,MEM_RELEASE);
#endif 
}

void MemoryArena::Initialize(Allocator* arena, uint32_t size)
{
#ifdef _WIN32
    arena->base = VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
#elif __APPLE__
    arena->base = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(arena->base != MAP_FAILED);
#endif
    arena->head = 0;
    arena->size = size;
}

void* MemoryArena::allocbytes(Allocator* a, ptrdiff_t allocSize, ptrdiff_t allocAlignment)
{
    // allocSize = max(allocSize, allocAlignment); //TODO JS: we repeatedly alloc same place if size < alignment
    // assert(allocSize >= allocAlignment);
    void* headPtr = static_cast<char*>(a->base) + a->head;
    size_t sizeLeft = a->size - a->head;
    void* res = std::align(allocAlignment, allocSize, headPtr, sizeLeft);
    assert(res);
    a->last = a->head;
    a->head = (static_cast<char*>(res) + allocSize) - static_cast<char*>(a->base); //bleh
    return res;
}

void ZeroInitializeRegion(ArenaAllocator a, ptrdiff_t start, ptrdiff_t size)
{
	memset((void*)((char*)a->base + start), 0, size);
}

void MemoryArena::FreeZeroInitialize(Allocator* a)
{
	ZeroInitializeRegion(a, 0, a->last);
    a->head = 0;
    a->last = 0;
}

void MemoryArena::Free(Allocator* a)
{
    //Should probably just always do this
#if _DEBUG
    FreeZeroInitialize(a);
    return;
#endif
    a->head = 0;
    a->last = 0;
}

void* MemoryArena::alloccopybytes(Allocator* a, void* ptr, size_t size_in_bytes)
{
    void* tgt = allocbytes(a, size_in_bytes);
    memcpy(tgt, ptr, size_in_bytes);
    return tgt;
}

ptrdiff_t MemoryArena::GetCurrentOffset(Allocator* a)
{
    auto out = a->head;
    a->cursor = a->head;
    return out;
}

void MemoryArena::FreeToOffset(Allocator* a, ptrdiff_t cursor)
{
	#if _DEBUG
	ZeroInitializeRegion(a, cursor, a->last - cursor);
	#endif 
    a->head = cursor;
}

