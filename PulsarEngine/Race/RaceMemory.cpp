#include <kamek.hpp>
#include <core/RK/RKSystem.hpp>
#include <MarioKartWii/Scene/GameScene.hpp>

//Memory of a race: 24 racers on the heaviest tracks come close to filling both of its heaps
namespace Pulsar {
namespace Race {

/*
AsyncCourseArchiveLoader::Init reserves 0x319000 bytes of MEM2 from boot on, to read the next track's file while the
menus are still open. Pulsar never uses that copy (805407d4 in SlotExpansion.cpp), so the heap was 3.1 MB lost. Without
it the game skips the early read by itself (80541b6c) and the memory goes to the scenes.
*/
kmWrite32(0x80541a70, 0x4e800020); //blr

//The MEM2 heap of the race being loaded or run, if this is its MEM1 heap
static EGG::ExpHeap* GetRaceMEM2(MEM::HeapHandle heap) {
    const EGG::SceneManager* mgr = RKSystem::mInstance.sceneManager;
    if(mgr == nullptr || mgr->currentScene == nullptr || mgr->currentScene->id != SCENE_ID_RACE) return nullptr;
    const ExpHeapGroup& heaps = static_cast<const GameScene*>(mgr->currentScene)->structsHeaps;
    if(heaps.heaps[0] == nullptr || heaps.heaps[0]->rvlHeap != heap) return nullptr;
    return heaps.heaps[1];
}

/*
From Retro Rewind (ZPL, 594f39f6): what no longer fits in the race's MEM1 heap goes to its MEM2 one, instead of nowhere.
Both heaps are emptied together at the end of the race.
*/
static void* AllocRaceObject(EGG::Heap& heap, u32 size, s32 alignment) {
    void* (EGG::Heap::*alloc)(u32, s32) = &EGG::Heap::alloc; //the virtual one, not the static one with the heap as an argument
    void* block = (heap.*alloc)(size, alignment);
    if(block != nullptr) return block;
    EGG::ExpHeap* mem2 = GetRaceMEM2(heap.rvlHeap);
    if(mem2 == nullptr || (mem2->dameFlag & 1)) return nullptr; //1: locked
    return mem2->alloc(size, alignment);
}
kmCall(0x802299f8, AllocRaceObject);

//The same for new with the heap named, which the race's UI uses. Heap::alloc itself is left alone: the archives ask it for one
//heap after the other and note which one they got
static void* NewInRaceHeap(u32 size, s32 alignment, EGG::Heap* heap) {
    void* block = EGG::Heap::alloc(size, alignment, heap);
    if(block != nullptr || heap == nullptr) return block;
    EGG::ExpHeap* mem2 = GetRaceMEM2(heap->rvlHeap);
    return mem2 != nullptr && !(mem2->dameFlag & 1) ? EGG::Heap::alloc(size, alignment, mem2) : nullptr;
}
kmBranch(0x80229dec, NewInRaceHeap); //new
kmBranch(0x80229e10, NewInRaceHeap); //new[]

//The same for the nw4r allocators (layouts and models), which do not go through EGG: the race's UI crashed without its panes
static void* AllocRaceLayout(MEM::HeapHandle heap, u32 size, s32 alignment) {
    void* block = MEM::AllocFromExpHeapEx(heap, size, alignment);
    if(block != nullptr) return block;
    EGG::ExpHeap* mem2 = GetRaceMEM2(heap);
    return mem2 != nullptr ? MEM::AllocFromExpHeapEx(mem2->rvlHeap, size, alignment) : nullptr;
}
kmBranch(0x80199b64, AllocRaceLayout);

//Those allocators give a block back to their own heap, so one that went to MEM2 has to go back there
static void FreeRaceLayout(MEM::HeapHandle heap, void* block) {
    if(reinterpret_cast<u32>(block) >= 0x90000000 && reinterpret_cast<u32>(heap) < 0x90000000) EGG::Heap::free(block, nullptr); //finds its heap
    else MEM::FreeToExpHeap(heap, block);
}
kmBranch(0x80199b6c, FreeRaceLayout);

}//namespace Race
}//namespace Pulsar
