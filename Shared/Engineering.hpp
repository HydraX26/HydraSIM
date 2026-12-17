#pragma once
#include "Model.hpp"
namespace hydra {
// Edits are transactional at the caller: edit a copy and commit on success.
std::string serializeDefinition(const Definition&);
void validateComponentSave(const fs::path& metadata,const Definition&);
void changeDimensions(Plant&,const Library&,const std::string&,int,int);
void changeParameter(Plant&,const Library&,const std::string&,const std::string&,double);
struct ChartTemplate {std::string text;unsigned omittedLinks=0;};
ChartTemplate exportChartTemplate(const Plant&,const Library&,const std::string& chart);
Plant instantiateChartTemplate(const Plant&,const Library&,const std::string& text,const std::string& chart,const std::string& prefix);
// Deleting a component removes its incident wires but preserves independent tag declarations.
struct RemovalImpact { size_t physical=0, signals=0, tags=0; };
RemovalImpact removalImpact(const Plant&,const std::string& id);
void removeEngineeringObject(Plant&,const Library&,const std::string& id);
void renameEngineeringObject(Plant&,const Library&,const std::string& oldId,const std::string& newId);
void renameEngineeringChart(Plant&,const std::string& oldPath,const std::string& newPath);
void unbindEngineeringTag(Plant&,const Library&,const std::string& symbol);
// Create a movable connector; migrate a direct signal binding atomically (parameters are not chart pins).
std::string placePlcConnector(Plant&,const Library&,const std::string& symbol,const std::string& chart,double x,double y);
void editConnection(Plant&,const Library&,const Link&,bool signal,bool remove);
}
