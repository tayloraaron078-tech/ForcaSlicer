#include "ForcaToolpathDesign.hpp"

#include "GUI.hpp" // from_u8 / into_u8
#include "GUI_App.hpp"
#include "GUI_ObjectList.hpp"
#include "GUI_Utils.hpp" // DPIDialog
#include "GLCanvas3D.hpp"
#include "I18N.hpp"
#include "MainFrame.hpp"
#include "MsgDialog.hpp"
#include "Plater.hpp"
#include "format.hpp"
#include "Widgets/ComboBox.hpp"
#include "Widgets/DialogButtons.hpp"
#include "Widgets/Label.hpp"
#include "Widgets/StateColor.hpp"
#include "Widgets/TextInput.hpp"
#include "libslic3r/BoundingBox.hpp"
#include "libslic3r/Config.hpp"
#include "libslic3r/Format/bbs_3mf.hpp"
#include "libslic3r/GCode/DesignedToolpath.hpp"
#include "libslic3r/Geometry.hpp"
#include "libslic3r/LocalesUtils.hpp"
#include "libslic3r/Model.hpp"
#include "libslic3r/ObjectID.hpp"
#include "libslic3r/Point.hpp"
#include "libslic3r/PresetBundle.hpp"
#include "libslic3r/PrintConfig.hpp"
#include "libslic3r/TriangleMesh.hpp"
#include "libslic3r/Utils.hpp"

#include <boost/algorithm/string/predicate.hpp>
#include <boost/filesystem/directory.hpp>
#include <boost/filesystem/operations.hpp>
#include <boost/filesystem/path.hpp>
#include <boost/log/trivial.hpp>
#include <boost/system/error_code.hpp>

#include <wx/busycursor.h>
#include <wx/colour.h>
#include <wx/defs.h>
#include <wx/event.h>
#include <wx/gdicmn.h>
#include <wx/scrolwin.h>
#include <wx/sizer.h>
#include <wx/string.h>
#include <wx/textctrl.h>
#include <wx/toplevel.h>
#include <wx/utils.h>
#include <wx/window.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <regex>
#include <string>
#include <utility>
#include <vector>

// The Python headers come last (PythonInterpreter pulls them in): they must follow the wx and standard headers.
#include "slic3r/plugin/PythonInterpreter.hpp"
#include "slic3r/plugin/host/PluginHostToolpath.hpp"

#include <pybind11/cast.h>
#include <pybind11/pybind11.h>
#include <pybind11/pytypes.h>

namespace Slic3r { namespace GUI {

namespace fs = boost::filesystem;
namespace py = pybind11;

namespace {

fs::path templates_dir() { return fs::path(resources_dir()) / "toolpath_templates"; }

// A template id names one of the templates that come with Forca: a module of that folder, nothing else. A project file
// may carry any text as the id.
bool is_template_id(const std::string &id)
{
    static const std::regex name("^[a-z][a-z0-9_]*$");
    boost::system::error_code ec;
    return std::regex_match(id, name) && id != "forca_toolpath" && fs::exists(templates_dir() / (id + ".py"), ec);
}

bool python_ready(std::string &error)
{
    PythonInterpreter &python = PythonInterpreter::instance();
    if (!python.is_initialized() && !python.initialize()) {
        error = _u8L("Forca's Python could not start:") + " " + python.last_error();
        return false;
    }
    return true;
}

// Imports forca_toolpath with the templates' folder on sys.path. Needs the GIL.
py::module_ import_helpers()
{
    const std::string dir  = templates_dir().string();
    py::list          path = py::module_::import("sys").attr("path");
    bool              found = false;
    for (const py::handle entry : path)
        found = found || (py::isinstance<py::str>(entry) && entry.cast<std::string>() == dir);
    if (!found)
        path.insert(0, dir);
    return py::module_::import("forca_toolpath");
}

std::optional<double> optional_number(const py::object &value)
{
    return value.is_none() ? std::nullopt : std::optional<double>(value.cast<double>());
}

double path_volume(const DesignedToolpath &path)
{
    double volume = 0.;
    for (const DesignedStep &step : path.steps)
        if (step.type == DesignedStep::Type::Move)
            volume += step.volume;
    return volume;
}

// Seconds the moves and pauses take at their own speeds: a lower bound (no acceleration, no Z limit, travels left out).
double path_time(const DesignedToolpath &path)
{
    double               time = 0.;
    std::optional<Vec3d> prev;
    for (const DesignedStep &step : path.steps)
        if (step.type == DesignedStep::Type::Dwell)
            time += step.value;
        else if (step.type == DesignedStep::Type::Move) {
            if (prev && step.speed > 0.)
                time += (step.position - *prev).norm() / step.speed;
            prev = step.position;
        }
    return time;
}

std::string mm(double value) { return float_to_string_decimal_point(value, 1); }

// What the design comes to on the selected printer and filament, as the dialog shows it.
wxString summary(const DesignedToolpath &path)
{
    const DynamicPrintConfig config  = wxGetApp().preset_bundle->full_config();
    const auto              *density = config.option<ConfigOptionFloats>("filament_density");
    const double             grams   = path_volume(path) / 1000. * (density != nullptr && density->get_at(0) > 0. ? density->get_at(0) : 1.24);
    DesignedGCode            gcode;
    try {
        gcode = designed_toolpath_gcode(path, config);
    } catch (const std::exception &e) {
        // TRN %1% is Forca's reason, such as the design being larger than the bed.
        return format_wxstr(_L("This design can't be printed on the selected printer: %1%"), e.what());
    }
    const Vec3d size = gcode.stats.max - gcode.stats.min;
    // TRN %1%, %2%, %3% are the width, depth and height in mm; %4% the plastic in grams; %5% a time such as "1h 20m".
    wxString text = format_wxstr(_L("%1% x %2% x %3% mm, %4% g of plastic, at least %5%"), mm(size.x()), mm(size.y()), mm(gcode.stats.max.z()),
                                 float_to_string_decimal_point(grams, 0), short_time(get_time_dhms(float(path_time(path)))));
    text += "\n";
    if (!gcode.head_known)
        text += _L("Printhead check: not done. The printer has no printhead outline (Printer settings > Basic information > Printhead outline).");
    else if (gcode.clearance.clear())
        text += std::isinf(gcode.clearance.min_spare) ?
                    _L("Printhead check: clear.") :
                    // TRN %1% is a distance in mm.
                    format_wxstr(_L("Printhead check: clear, %1% mm to spare."), float_to_string_decimal_point(gcode.clearance.min_spare, 2));
    else {
        const Vec3d at = gcode.clearance.hits.front().nozzle - to_3d(gcode.origin, 0.);
        // TRN %1% is a number of moves; %2%, %3%, %4% are X, Y and Z in mm, around the design's centre.
        text += format_wxstr(_L("Printhead check: the head would hit printed plastic on %1% moves, first at X %2%, Y %3%, Z %4% (from the design's centre)."),
                             gcode.clearance.hit_moves, mm(at.x()), mm(at.y()), mm(at.z()));
    }
    return text;
}

class ToolpathDialog : public DPIDialog
{
public:
    ToolpathDialog(wxWindow *parent, std::vector<ToolpathTemplate> templates, const std::optional<DesignedToolpathRecipe> &recipe)
        : DPIDialog(parent ? parent : static_cast<wxWindow *>(wxGetApp().mainframe), wxID_ANY,
                    recipe ? _L("Toolpath parameters") : _L("Add designed toolpath"), wxDefaultPosition, wxDefaultSize,
                    wxCAPTION | wxCLOSE_BOX | wxRESIZE_BORDER)
        , m_templates(std::move(templates))
    {
        SetBackgroundColour(*wxWHITE);
        SetFont(Label::Body_14);
        auto *sizer = new wxBoxSizer(wxVERTICAL);

        m_choice = new ::ComboBox(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxSize(FromDIP(320), -1), 0, nullptr, wxCB_READONLY);
        for (const ToolpathTemplate &t : m_templates)
            m_choice->Append(from_u8(t.name));
        sizer->Add(m_choice, 0, wxLEFT | wxRIGHT | wxTOP, FromDIP(12));
        m_description = new Label(this, wxEmptyString, LB_AUTO_WRAP);
        m_description->SetMinSize(wxSize(FromDIP(620), -1));
        sizer->Add(m_description, 0, wxEXPAND | wxALL, FromDIP(12));

        m_list = new wxScrolledWindow(this, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxVSCROLL);
        m_list->SetBackgroundColour(*wxWHITE);
        m_list->SetScrollRate(0, FromDIP(10));
        m_list->SetMinSize(wxSize(FromDIP(620), FromDIP(420)));
        sizer->Add(m_list, 1, wxEXPAND | wxLEFT | wxRIGHT, FromDIP(12));

        m_summary = new Label(this, _L("Check shows the design's size, plastic and time, and checks it against the printhead."), LB_AUTO_WRAP);
        m_summary->SetMinSize(wxSize(FromDIP(620), FromDIP(60)));
        sizer->Add(m_summary, 0, wxEXPAND | wxALL, FromDIP(12));

        auto *buttons = new DialogButtons(this, {"Reset", L("Check"), "OK", "Cancel"}, "OK", 2);
        buttons->GetFIRST()->SetToolTip(_L("Set every parameter back to the template's default."));
        buttons->GetFIRST()->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { show_parameters(m_template, {}); });
        buttons->GetButtonFromIndex(1)->SetToolTip(_L("Make the path from these values and check it."));
        buttons->GetButtonFromIndex(1)->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { design(); });
        buttons->GetOK()->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { finish(); });
        buttons->GetCANCEL()->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { EndModal(wxID_CANCEL); });
        sizer->Add(buttons, 0, wxEXPAND | wxTOP, FromDIP(8));

        size_t first = 0;
        if (recipe)
            for (size_t i = 0; i < m_templates.size(); ++i)
                if (m_templates[i].id == recipe->template_id)
                    first = i;
        m_choice->SetSelection(int(first));
        m_choice->Bind(wxEVT_COMBOBOX, [this](wxCommandEvent &) {
            if (m_choice->GetSelection() >= 0)
                show_parameters(size_t(m_choice->GetSelection()), {});
        });
        show_parameters(first, recipe ? recipe->values : std::vector<std::pair<std::string, double>>());

        SetSizerAndFit(sizer);
        CenterOnParent();
        wxGetApp().UpdateDlgDarkUI(this);
    }

    const DesignedToolpathRecipe                  &recipe() const { return m_recipe; }
    const std::shared_ptr<const DesignedToolpath> &path() const { return m_path; }

protected:
    void on_dpi_changed(const wxRect &) override
    {
        m_choice->Rescale();
        for (TextInput *input : m_inputs)
            input->Rescale();
        m_list->SetScrollRate(0, FromDIP(10));
        GetSizer()->SetSizeHints(this);
        Refresh();
    }

private:
    void show_parameters(size_t index, const std::vector<std::pair<std::string, double>> &values)
    {
        m_template = index;
        m_path.reset();
        const ToolpathTemplate &t = m_templates[index];
        m_description->SetLabelText(from_u8(t.description));
        m_list->DestroyChildren();
        m_inputs.clear();
        auto *grid = new wxFlexGridSizer(3, FromDIP(6), FromDIP(12));
        grid->AddGrowableCol(0, 1);
        for (const ToolpathParameter &param : t.parameters) {
            double value = param.value;
            for (const auto &[name, v] : values)
                if (name == param.name)
                    value = v;
            auto *label = new Label(m_list, Label::Body_14, wxEmptyString);
            label->SetLabelText(from_u8(param.tooltip.empty() ? param.name : param.tooltip));
            label->Wrap(FromDIP(360));
            grid->Add(label, 1, wxALIGN_CENTER_VERTICAL);
            auto *input = new TextInput(m_list, from_u8(number_text(value, param.whole)), "", "", wxDefaultPosition, wxSize(FromDIP(110), -1));
            if (param.min && param.max)
                // TRN The range of a parameter: %1% and %2% are numbers.
                input->SetToolTip(format_wxstr(_L("From %1% to %2%"), number_text(*param.min, param.whole), number_text(*param.max, param.whole)));
            grid->Add(input, 0, wxALIGN_CENTER_VERTICAL);
            auto *unit = new Label(m_list, Label::Body_12, wxEmptyString);
            unit->SetLabelText(from_u8(param.unit));
            unit->SetForegroundColour(StateColor::darkModeColorFor(wxColour("#5C5C5C")));
            grid->Add(unit, 0, wxALIGN_CENTER_VERTICAL);
            m_inputs.push_back(input);
        }
        auto *list_sizer = new wxBoxSizer(wxVERTICAL);
        list_sizer->Add(grid, 0, wxEXPAND | wxALL, FromDIP(4));
        m_list->SetSizer(list_sizer);
        m_list->FitInside();
        m_list->Scroll(0, 0);
        wxGetApp().UpdateDlgDarkUI(this);
        Layout();
    }

    static std::string number_text(double value, bool whole)
    {
        return whole ? std::to_string(std::lround(value)) : float_to_string_decimal_point(value);
    }

    // The values as typed, checked against the template's ranges. Empty, with the field focused, when one is wrong.
    std::optional<DesignedToolpathRecipe> read_values()
    {
        const ToolpathTemplate &t = m_templates[m_template];
        DesignedToolpathRecipe  recipe;
        recipe.template_id = t.id;
        for (size_t i = 0; i < t.parameters.size(); ++i) {
            const ToolpathParameter &param = t.parameters[i];
            const std::string        text  = into_u8(m_inputs[i]->GetTextCtrl()->GetValue());
            double                   value = 0.;
            bool                     ok    = false;
            try {
                size_t used = 0;
                value       = std::stod(text, &used);
                ok          = used > 0 && text.find_first_not_of(" \t", used) == std::string::npos && std::isfinite(value);
            } catch (const std::exception &) {
            }
            if (ok && param.whole)
                ok = std::abs(value - std::round(value)) < 1e-9;
            if (ok && ((param.min && value < *param.min) || (param.max && value > *param.max)))
                ok = false;
            if (!ok) {
                const wxString label = from_u8(param.tooltip.empty() ? param.name : param.tooltip);
                MessageDialog(this,
                              param.min && param.max ?
                                  // TRN %1% is a parameter's description; %2% and %3% are numbers.
                                  format_wxstr(_L("\"%1%\" needs a number from %2% to %3%."), label, number_text(*param.min, param.whole),
                                               number_text(*param.max, param.whole)) :
                                  // TRN %1% is a parameter's description.
                                  format_wxstr(_L("\"%1%\" needs a number."), label),
                              GetTitle(), wxOK | wxICON_WARNING)
                    .ShowModal();
                m_inputs[i]->GetTextCtrl()->SetFocus();
                return std::nullopt;
            }
            recipe.values.emplace_back(param.name, value);
        }
        return recipe;
    }

    bool design()
    {
        const std::optional<DesignedToolpathRecipe> recipe = read_values();
        if (!recipe)
            return false;
        if (m_path && recipe->values == m_recipe.values && recipe->template_id == m_recipe.template_id)
            return true;
        std::string error;
        {
            wxBusyCursor busy;
            m_path = forca_toolpath_design(*recipe, error);
        }
        if (!m_path) {
            // TRN %1% is the error the template's Python code gave.
            m_summary->SetLabelText(format_wxstr(_L("The template could not make the path: %1%"), error));
            Layout();
            return false;
        }
        m_recipe = *recipe;
        m_summary->SetLabelText(summary(*m_path));
        Layout();
        return true;
    }

    void finish()
    {
        if (!design())
            return;
        DesignedGCode gcode;
        try {
            gcode = designed_toolpath_gcode(*m_path, wxGetApp().preset_bundle->full_config());
        } catch (const std::exception &) {
            // The bed may be another plate's or too small at its centre: the plate's own check tells when it slices.
        }
        if (!gcode.clearance.clear() &&
            MessageDialog(this, _L("The printhead would hit printed plastic somewhere along this path. Use it anyway?"), GetTitle(),
                          wxYES_NO | wxNO_DEFAULT | wxICON_WARNING)
                    .ShowModal() != wxID_YES)
            return;
        EndModal(wxID_OK);
    }

    std::vector<ToolpathTemplate>           m_templates;
    size_t                                  m_template = 0;
    ::ComboBox                             *m_choice   = nullptr;
    Label                                  *m_description = nullptr;
    wxScrolledWindow                       *m_list     = nullptr;
    Label                                  *m_summary  = nullptr;
    std::vector<TextInput *>                m_inputs;
    DesignedToolpathRecipe                  m_recipe;
    std::shared_ptr<const DesignedToolpath> m_path;
};

std::optional<std::pair<DesignedToolpathRecipe, std::shared_ptr<const DesignedToolpath>>> ask(Plater &plater,
                                                                                            const std::optional<DesignedToolpathRecipe> &recipe)
{
    std::string                   error;
    std::vector<ToolpathTemplate> templates;
    {
        wxBusyCursor busy;
        templates = forca_toolpath_templates(error);
    }
    if (templates.empty()) {
        show_error(&plater, error.empty() ? _L("No toolpath templates were found.") : from_u8(error));
        return std::nullopt;
    }
    ToolpathDialog dlg(&plater, std::move(templates), recipe);
    if (dlg.ShowModal() != wxID_OK || !dlg.path())
        return std::nullopt;
    return std::make_pair(dlg.recipe(), dlg.path());
}

std::string template_name(const DesignedToolpathRecipe &recipe)
{
    std::string error;
    for (const ToolpathTemplate &t : forca_toolpath_templates(error))
        if (t.id == recipe.template_id)
            return t.name;
    return recipe.template_id;
}

} // namespace

std::vector<ToolpathTemplate> forca_toolpath_templates(std::string &error)
{
    std::vector<ToolpathTemplate> out;
    if (!python_ready(error))
        return out;
    PythonGILState gil;
    if (!gil) {
        error = _u8L("Forca's Python is shutting down.");
        return out;
    }
    std::vector<std::string>  ids;
    boost::system::error_code ec;
    for (fs::directory_iterator it(templates_dir(), ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".py" && is_template_id(it->path().stem().string()))
            ids.push_back(it->path().stem().string());
    try {
        import_helpers();
        for (const std::string &id : ids) {
            try {
                const py::module_ module = py::module_::import(id.c_str());
                if (!py::hasattr(module, "PARAMETERS") || !py::hasattr(module, "design"))
                    continue;
                ToolpathTemplate t;
                t.id          = id;
                t.name        = py::hasattr(module, "NAME") ? module.attr("NAME").cast<std::string>() : id;
                t.description = py::hasattr(module, "DESCRIPTION") ? module.attr("DESCRIPTION").cast<std::string>() : std::string();
                for (const auto &[key, param] : module.attr("PARAMETERS").cast<py::dict>()) {
                    ToolpathParameter p;
                    p.name                 = key.cast<std::string>();
                    const py::object value = param.attr("default");
                    p.whole                = py::isinstance<py::int_>(value) && !py::isinstance<py::bool_>(value);
                    p.value                = value.cast<double>();
                    p.unit                 = param.attr("unit").cast<std::string>();
                    p.tooltip              = param.attr("tooltip").cast<std::string>();
                    p.min                  = optional_number(param.attr("minimum"));
                    p.max                  = optional_number(param.attr("maximum"));
                    t.parameters.push_back(std::move(p));
                }
                out.push_back(std::move(t));
            } catch (const py::error_already_set &e) {
                BOOST_LOG_TRIVIAL(error) << "Toolpath template " << id << " could not be read: " << e.what();
                error = e.what();
            }
        }
    } catch (const py::error_already_set &e) {
        error = e.what();
    }
    std::sort(out.begin(), out.end(), [](const ToolpathTemplate &a, const ToolpathTemplate &b) { return a.name < b.name; });
    return out;
}

std::shared_ptr<const DesignedToolpath> forca_toolpath_design(const DesignedToolpathRecipe &recipe, std::string &error)
{
    if (!is_template_id(recipe.template_id)) {
        // TRN %1% is the name of a toolpath template.
        error = format(_u8L("There is no toolpath template \"%1%\"."), recipe.template_id);
        return nullptr;
    }
    if (!python_ready(error))
        return nullptr;
    PythonGILState gil;
    if (!gil) {
        error = _u8L("Forca's Python is shutting down.");
        return nullptr;
    }
    try {
        const py::module_ helpers = import_helpers();
        const py::module_ module  = py::module_::import(recipe.template_id.c_str());
        py::dict          numbers;
        for (const auto &[name, value] : recipe.values)
            numbers[py::str(name)] = value;
        const py::object design = module.attr("design")(helpers.attr("values_from")(module, numbers));
        return std::make_shared<const DesignedToolpath>(designed_toolpath_from_python(
            design.attr("steps"), design.attr("name").cast<std::string>(), design.attr("max_z_speed").cast<double>(),
            design.attr("stitch_radius").cast<double>(), design.attr("stitch_depth").cast<double>()));
    } catch (const py::error_already_set &e) {
        error = e.what();
    } catch (const std::exception &e) {
        error = e.what();
    }
    return nullptr;
}

void forca_toolpath_make_missing(Model &model)
{
    for (ModelObject *object : model.objects) {
        if (!object->is_designed_toolpath() || object->forca_toolpath_path)
            continue;
        const std::optional<DesignedToolpathRecipe> recipe = DesignedToolpathRecipe::from_json(object->forca_toolpath);
        std::string                                 error;
        if (recipe)
            object->forca_toolpath_path = forca_toolpath_design(*recipe, error);
        if (!object->forca_toolpath_path)
            BOOST_LOG_TRIVIAL(error) << "Designed toolpath " << object->name << " could not be made again: " << error;
    }
}

void forca_toolpath_add(Plater &plater)
{
    const auto chosen = ask(plater, std::nullopt);
    if (!chosen)
        return;
    const auto &[recipe, path] = *chosen;
    TriangleMesh outline       = designed_toolpath_outline(*path);
    if (outline.empty()) {
        show_error(&plater, _L("The design has no plastic to print."));
        return;
    }

    Plater::TakeSnapshot snapshot(&plater, _u8L("Add designed toolpath"));
    Model               &model  = plater.model();
    ModelObject         *object = model.add_object();
    object->name                = template_name(recipe);
    object->add_instance();
    const BoundingBoxf3 box = outline.bounding_box();
    // Not centred on its geometry: the mesh stays in the design's coordinates, so the volume and instance place the
    // design exactly as they place the mesh (Print::designed_toolpath).
    ModelVolume *volume = object->add_volume(std::move(outline), ModelVolumeType::MODEL_PART, false);
    volume->name        = object->name;
    object->config.set_key_value("extruder", new ConfigOptionInt(1));
    object->forca_toolpath      = recipe.to_json();
    object->forca_toolpath_path = path;
    object->translate(-box.center().x(), -box.center().y(), 0.);
    object->invalidate_bounding_box();
    Slic3r::save_object_mesh(*object);
    const Vec2d bed_centre = plater.build_volume().bed_center();
    const auto  cell       = plater.canvas3D()->get_nearest_empty_cell({ bed_centre.x(), bed_centre.y() });
    object->instances.front()->set_offset(Vec3d(cell.x(), cell.y(), 0.));
    object->ensure_on_bed();
    model.set_assembly_pos(object);
    wxGetApp().obj_list()->paste_objects_into_list({ model.objects.size() - 1 });
}

void forca_toolpath_edit(Plater &plater, size_t obj_idx)
{
    Model &model = plater.model();
    if (obj_idx >= model.objects.size() || !model.objects[obj_idx]->is_designed_toolpath())
        return;
    const ObjectID object_id = model.objects[obj_idx]->id();
    const auto     chosen    = ask(plater, DesignedToolpathRecipe::from_json(model.objects[obj_idx]->forca_toolpath));
    if (!chosen)
        return;
    // The object may have moved in the list while the dialog was open.
    obj_idx = model.objects.size();
    for (size_t i = 0; i < model.objects.size(); ++i)
        if (model.objects[i]->id() == object_id)
            obj_idx = i;
    if (obj_idx == model.objects.size())
        return;
    const auto &[recipe, path] = *chosen;
    TriangleMesh outline       = designed_toolpath_outline(*path);
    if (outline.empty()) {
        show_error(&plater, _L("The design has no plastic to print."));
        return;
    }

    plater.take_snapshot(_u8L("Change designed toolpath"));
    ModelObject &object = *model.objects[obj_idx];
    size_t       old    = object.volumes.size();
    for (size_t i = 0; i < object.volumes.size() && old == object.volumes.size(); ++i)
        if (object.volumes[i]->is_model_part())
            old = i;
    // The new outline takes the old one's transformation: the design's origin stays where it was on the plate.
    ModelVolume *volume = object.add_volume(std::move(outline), ModelVolumeType::MODEL_PART, false);
    if (old < object.volumes.size() - 1) {
        volume->set_transformation(object.volumes[old]->get_transformation());
        volume->config.apply(object.volumes[old]->config);
        volume->name = object.volumes[old]->name;
        object.delete_volume(old);
    }
    object.forca_toolpath      = recipe.to_json();
    object.forca_toolpath_path = path;
    object.sort_volumes(true);
    object.invalidate_bounding_box();
    object.ensure_on_bed();
    wxGetApp().obj_list()->add_volumes_to_object_in_list(obj_idx);
    wxGetApp().obj_list()->update_info_items(obj_idx);
    plater.changed_object(int(obj_idx));
}

}} // namespace Slic3r::GUI
