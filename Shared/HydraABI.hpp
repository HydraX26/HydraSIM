#pragma once
#include <cstdint>
#if defined(_WIN32)
#define HYDRA_EXPORT extern "C" __declspec(dllexport)
#else
#define HYDRA_EXPORT extern "C" __attribute__((visibility("default")))
#endif
namespace hydra {
inline constexpr std::uint32_t abi_version=3;
enum FieldRole : std::uint32_t { parameter=1, state=2, input=3, output=4 };
// Pointers are borrowed from the module; all storage is freed by its owning module.
struct Field { const char* object; const char* name; const char* schema; std::uint32_t role; std::uint32_t tunable; double minimum, maximum; };
using TraceCallback = void (*)(void*,std::uint32_t,const char*,const char*);
struct Api {
    std::uint32_t abi, size, fieldCount;
    const Field* fields;
    void* (*create)(); void (*destroy)(void*);
    int (*refresh)(void*); int (*step)(void*,double);
    double (*time)(const void*); int (*setTime)(void*,double);
    int (*get)(const void*,std::uint32_t,double*);
    int (*set)(void*,std::uint32_t,double);
    const char* (*error)(const void*);
    void (*setTrace)(void*,TraceCallback,void*);
    int (*copyState)(void* destination,const void* source);
    // Disconnects (on=1) or reconnects (on=0) an input from its signal connection so a written value stays (SIMIT FIX/UNFIX).
    int (*fix)(void*,std::uint32_t field,int on);
};
using GetApi = const Api* (*)();
}
