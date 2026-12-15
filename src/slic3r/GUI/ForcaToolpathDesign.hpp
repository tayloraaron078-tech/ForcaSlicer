#pragma once

#include "libslic3r/GCode/DesignedToolpath.hpp"

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace Slic3r {
class Model;
namespace GUI {
class Plater;

// Forca: designed toolpath objects on the plate (docs/HLSD/designed-toolpaths.md). A template (a Python module in
// resources/toolpath_templates) designs a path from its parameters; the object on the plate shows the path's outline
// and keeps the template and values (the recipe) with the path, and its plate prints the path itself.

struct ToolpathParameter
{
    std::string           name;
    std::string           unit;
    std::string           tooltip;
    double                value = 0.; // the template's default
    std::optional<double> min;
    std::optional<double> max;
    bool                  whole = false; // a count: only whole numbers
};

struct ToolpathTemplate
{
    std::string                    id; // module name
    std::string                    name;
    std::string                    description;
    std::vector<ToolpathParameter> parameters;
};

// The templates that come with Forca, by name. Empty with `error` set when Forca's Python cannot read them.
std::vector<ToolpathTemplate> forca_toolpath_templates(std::string &error);

// Runs the recipe's template with its values. Null with `error` set when the template fails.
std::shared_ptr<const DesignedToolpath> forca_toolpath_design(const DesignedToolpathRecipe &recipe, std::string &error);

// Makes the path again for every designed toolpath object that has its recipe but not its path (after undo or redo).
void forca_toolpath_make_missing(Model &model);

// Add > Designed toolpath...: choose a template, set its parameters and put it on the plate.
void forca_toolpath_add(Plater &plater);
// Toolpath parameters...: change a designed toolpath object's parameters; the object keeps its place on the plate.
void forca_toolpath_edit(Plater &plater, size_t obj_idx);

} // namespace GUI
} // namespace Slic3r
