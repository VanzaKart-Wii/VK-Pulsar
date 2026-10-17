#include <kamek.hpp>
#include <Race/Players24/Players24.hpp>
#include <Race/Players24/Patches.hpp>

namespace Pulsar {
namespace Players24 {

static void* GetEffectPtr(const u32* handle) {
    if(reinterpret_cast<u32>(handle) < 0x80000000) return nullptr;
    u32* object = reinterpret_cast<u32*>(handle[1]);
    if(object == nullptr || object[2] != handle[0]) return nullptr;
    return object;
}

static void* unusedTrampoline;
static const FuncHook funcs[] ={
    { 0x800375f0, 0x80830004, reinterpret_cast<const void*>(GetEffectPtr), &unusedTrampoline },
};
static PatchSet effectHandleSet("Effect handle", nullptr, 0, nullptr, 0, nullptr, 0, nullptr, 0,
    funcs, P24_COUNT(funcs), true);

}
}
