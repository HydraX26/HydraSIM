#pragma once
// SIMIT behaviour syntax (SIMIT manual 7.7) translated to HydraSIM C++.
// A SIMIT-language component keeps its behaviour in a .simit file with the CTE sections
//   //#section Functions, //#section Initialization, //#section Cyclic calculation, //#end
// and is translated when a plant or component is built.
#include "Model.hpp"
#include <string>
#include <vector>
namespace hydra {
struct SimitDiagnostic { std::string section; int line=0; std::string message; };
struct SimitTranslation { std::string cpp; std::vector<SimitDiagnostic> errors; };
// Section texts of a .simit source (missing sections are empty; a file without markers is the cyclic calculation).
struct SimitSections { std::string functions, initialization, cyclic; };
SimitSections splitSimitSections(const std::string& source);
std::string joinSimitSections(const SimitSections&);
SimitTranslation translateSimit(const Definition& d,const std::string& source);
// The C++ header for a component: the source itself for C++ components, the translation for SIMIT ones.
// Throws Error with "Section(line): message" diagnostics when SIMIT code cannot be translated.
std::string behaviourHeader(const Definition& d,const std::string& source);
// Names the SIMIT code can use, for the CTE "Signals" task card: name, signal type, data type.
struct SimitSignal { std::string name, kind, type; };
std::vector<SimitSignal> simitSignals(const Definition& d);
}
