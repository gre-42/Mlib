#include "Macro_Recorder.hpp"
#include <Mlib/Macro_Executor/Macro_Line_Executor.hpp>
#include <Mlib/Macro_Executor/Replacement_Parameter.hpp>
#include <Mlib/Misc/Argument_List.hpp>
#include <Mlib/Os/Os.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace Mlib;

MacroRecorder::MacroRecorder() = default;

MacroRecorder::~MacroRecorder() = default;

void MacroRecorder::operator()(const MacroLineExecutor& macro_line_executor)
{
    if (macro_line_executor.script_filename_.filename().u8string().ends_with(u8".scn.json")) {
        std::scoped_lock lock{ include_mutex_ };
        auto preferred = macro_line_executor.script_filename_;
        if (any(macro_line_executor.verbosity_)) {
            linfo() << std::format("Checking if \"{}\" was already included", preferred.string());
        }
        if (!included_files_.insert(std::move(preferred.make_preferred())).second) {
            if (any(macro_line_executor.verbosity_)) {
                linfo() << std::format("Skipping \"{}\", it was already included", preferred.string());
            }
            return;
        }
        auto ifs = create_ifstream(macro_line_executor.script_filename_, std::ios::binary);
        if (ifs->fail()) {
            throw std::runtime_error(std::format("Could not open script file for read: \"{}\"", macro_line_executor.script_filename_.string()));
        }
        if (any(macro_line_executor.verbosity_)) {
            linfo() << std::format("Processing JSON scene file \"{}\"", macro_line_executor.script_filename_.string());
        }
        nlohmann::json j;
        try {
            *ifs >> j;
        } catch (const nlohmann::json::exception& e) {
            throw std::runtime_error(std::format("Error loading file \"{}\": {}", macro_line_executor.script_filename_.string(), e.what()));
        }
        if (!ifs->eof() && ifs->fail()) {
            throw std::runtime_error(std::format("Error reading from file: \"{}\"", macro_line_executor.script_filename_.string()));
        }
        macro_line_executor(j, nullptr);
    } else if (macro_line_executor.script_filename_.extension() == ".json") {
        auto rp = ReplacementParameterAndFilename::from_json(macro_line_executor.script_filename_);
        if (any(macro_line_executor.verbosity_)) {
            linfo() << "Processing JSON macro \"" << rp.rp.on_execute << '"';
        }
        macro_line_executor(rp.rp.on_execute, nullptr);
    } else {
        throw std::runtime_error(std::format("Unknown script file extension: \"{}\"", macro_line_executor.script_filename_.string()));
    }
}
