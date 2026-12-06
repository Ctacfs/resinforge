#pragma once

// PrusaSlicer INI compatibility for printer profiles: import from a single exported configuration or a
// configuration bundle ([printer:<name>] sections, `inherits`), and export as a single configuration.
// ResinForge-only fields travel as `; resinforge.<key> = <value>` comment lines, which PrusaSlicer ignores.

#include "resinforge/core/printer.hpp"
#include "resinforge/core/resin.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace resinforge::core {

struct ImportedPrinter
{
    PrinterProfile profile;
    std::vector<std::string> defaulted;   // profile fields taken from the default printer
    std::vector<std::string> ignoredKeys; // INI keys without a ResinForge equivalent
};

struct PrinterImport
{
    std::vector<ImportedPrinter> printers;
    std::string error; // set when nothing could be imported
};

// `fallbackName` names a printer when the file carries no name (e.g. the file's base name).
PrinterImport importPrusaPrinters(std::string_view text, std::string_view fallbackName);
std::string exportPrusaPrinter(const PrinterProfile& profile);

struct ImportedResin
{
    ResinProfile profile;
    std::vector<std::string> defaulted;
    std::vector<std::string> ignoredKeys;
};

struct ResinImport
{
    std::vector<ImportedResin> resins;
    std::string error;
};

// SLA materials from a single exported configuration or a bundle ([sla_material:<name>] sections).
ResinImport importPrusaResins(std::string_view text, std::string_view fallbackName);
std::string exportPrusaResin(const ResinProfile& profile);

// Output formats PrusaSlicer can write itself (`sla_archive_format`).
bool prusaKnowsArchiveFormat(std::string_view format);

} // namespace resinforge::core
