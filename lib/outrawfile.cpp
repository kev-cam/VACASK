#include <cstring>
#include <cstdlib>
#include "outrawfile.h"
#include "options.h"
#include "simulator.h"
#include "libplatform.h"
#include <format>
#include <iomanip>
#include <filesystem>
#include <sstream>
#include "common.h"
#ifdef VACASK_SVCD
#include "svcd_spice.h"
#endif


namespace NAMESPACE {

// std::endl is slow because it flushes the stream, use \n

OutputRawfile::OutputRawfile(const std::string& baseName, Output::SourcesList& sources, Flags f) 
    : Output(baseName, sources), FlagBase(f), fileName(baseName+".raw"), storeName(baseName+".svcd"), svcd(nullptr) {
    // Delete old file before opening (a link into svcdfs too)
    std::error_code ec;
    if (std::filesystem::is_symlink(fileName, ec) || std::filesystem::exists(fileName, ec)) {
        std::filesystem::remove(fileName, ec);
    }
}

OutputRawfile::~OutputRawfile() {
#ifdef VACASK_SVCD
    if (svcd) {
        // Not finished (an analysis that failed): the store as far as it 
        // got, and its raw file (as a raw file written as far as it got 
        // stays unless strictoutput removes it)
        svcd_spice_close(svcd, nullptr, 0);
        svcd = nullptr;
    }
#endif
    outStream.close();
}

OutputRawfile::Flags OutputRawfile::formatFlags(Id rawfile) {
    if (rawfile==SimulatorOptions::rawfileBinary) {
        return Flags::Binary;
    }
    if (rawfile==SimulatorOptions::rawfileSvcd) {
        // SVCD_RAW=binary: raw files as rawfile="binary" writes them
        const char* mode = std::getenv("SVCD_RAW");
        bool binary = mode && std::strcmp(mode, "binary")==0;
        return (haveSvcd() && !binary) ? (Flags::Binary | Flags::Svcd) : Flags::Binary;
    }
    return Flags::None;
}

bool OutputRawfile::haveSvcd() {
#ifdef VACASK_SVCD
    return true;
#else
    return false;
#endif
}

// The header up to the data; with points=false the point count is left for 
// later: in the raw file 16 spaces to write it over, in a store the marker 
// the count replaces when the raw file is made from it
std::string OutputRawfile::header(bool svcdMarker) const {
    std::ostringstream h;
    h << "Title: " << title_ << "\n";
    // Thread-safe local timestamp; asctime/localtime use shared static buffers.
    // floor<seconds> drops sub-second digits so %S matches asctime's layout.
    h << "Date: " << formattedTimestamp() << "\n";
    h << "Plotname: " << plotname_ << "\n";
    h << "Flags: " << (checkFlags(Flags::Complex) ? "complex" : "real" ) 
      << (checkFlags(Flags::Padded) ? "" : " unpadded") << "\n";
    h << "No. Variables: " << std::to_string(srcs.size()) << "\n";
    h << "No. Points: ";
    if (svcdMarker) {
#ifdef VACASK_SVCD
        // The count in a field of 16, as the raw file has it
        h << SVCD_SPICE_POINTS << std::string(16-std::string(SVCD_SPICE_POINTS).size(), ' ') << "\n";
#endif
    } else {
        h << "                \n"; // 16 spaces for point count
    }
    // Add "Dimensions: n,n,n,...\n" for plots with multidimensional vectors
    h << "Variables:\n";
    for(size_t i=0; i<srcs.size(); i++) {
        h << "\t" << std::to_string(i) << "\t" << std::string(srcs[i].name()) << "\t" << "notype"; 
        // TODO: add " dims=n,n,n,...\n" for rawfiles with vectors of different length
        h << "\n"; 
    }
    h << (checkFlags(Flags::Binary) ? "Binary:\n" : "Values:\n");
    return h.str();
}

// A store for the points: true if it is open, false to write the raw file 
bool OutputRawfile::svcdPrologue(ErrorConsumer& errors) {
#ifdef VACASK_SVCD
    // Binary points, real or complex, against time (a transient's) or 
    // frequency (AC, noise, HB, ...); in a sweep the sweep's parameters 
    // come first.  An operating point or a DC sweep is written as before: 
    // a store costs ~40 ms to make (a loop of a thousand operating points 
    // would take 40 s instead of 0.1 s)
    if (!checkFlags(Flags::Svcd) || !checkFlags(Flags::Binary) || srcs.size()==0) {
        return false;
    }
    size_t axis = srcs.size();
    const char* axisUnit = nullptr;
    for(const char* name : {"time", "frequency"}) {
        for(size_t i=0; i<srcs.size() && axis==srcs.size(); i++) {
            if (std::string(srcs[i].name())==name) {
                axis = i;
                axisUnit = std::string(name)=="time" ? "s" : "Hz";
            }
        }
    }
    if (axis==srcs.size()) {
        return false;
    }
    const bool complex = checkFlags(Flags::Complex);
    std::string hdr = header(true);
    std::vector<std::string> names;
    std::vector<const char*> namePtrs, units;
    for(size_t i=0; i<srcs.size(); i++) {
        names.push_back(std::string(srcs[i].name()));
    }
    for(size_t i=0; i<srcs.size(); i++) {
        namePtrs.push_back(names[i].c_str());
        units.push_back(i==axis ? axisUnit : nullptr);
    }
    std::string scope = std::filesystem::path(baseName_).filename().string();
    svcd_spice_opts o{};
    o.header = hdr.c_str();
    o.nvars = srcs.size();
    o.names = namePtrs.data();
    o.units = units.data();
    o.scope = scope.c_str();
    o.t_stop = 0;
    o.axis = axis;
    o.complex = complex ? 1 : 0;
    // The raw file from the start (a link into svcdfs: it shows the run as 
    // it goes, and what it got to if VACASK is stopped by a signal), else 
    // written at the end
    o.raw = fileName.c_str();
    char err[512] = "";
    std::error_code ec;
    std::filesystem::remove_all(storeName, ec);
    svcd = svcd_spice_open(storeName.c_str(), &o, err, sizeof err);
    if (!svcd) {
        // No store (the raw file is written instead)
        Simulator::wrn() << "Warning, cannot write '" << storeName << "' (" << err << "), writing '" << fileName << "'.\n";
        return false;
    }
    row.assign(srcs.size() * (complex ? 2 : 1), 0.0);
    count = 0;
    return true;
#else
    return false;
#endif
}

bool OutputRawfile::prologue(ErrorConsumer& errors) {
    if (svcdPrologue(errors)) {
        return true;
    }
    outStream.open(fileName, std::ios::binary | std::ios::out | std::ios::trunc);
    if (outStream.fail()) {
        errors.push(OutputRawfileWriteFailed{fileName});
        return false;
    }
    std::string hdr = header(false);
    // The point count goes over the 16 spaces after "No. Points: "
    auto at = hdr.find("No. Points: ");
    outStream << hdr.substr(0, at + 12);
    pointCountPos = outStream.tellp();
    outStream << hdr.substr(at + 12);
    if (!checkFlags(Flags::Binary)) {
        outStream << std::scientific << std::setprecision(15);
    }

    count=0;

    if (outStream.fail()) {
        errors.push(OutputRawfileWriteFailed{fileName});
        return false;
    }

    return true;
}

bool OutputRawfile::addPoint(ErrorConsumer& errors) {
#ifdef VACASK_SVCD
    if (svcd) {
        if (checkFlags(Flags::Complex)) {
            for(size_t i=0; i<srcs.size(); i++) {
                Complex c = srcs[i].getC();
                row[2*i] = c.real();
                row[2*i+1] = c.imag();
            }
        } else {
            for(size_t i=0; i<srcs.size(); i++) {
                row[i] = srcs[i].getR();
            }
        }
        if (svcd_spice_point(svcd, row.data())) {
            errors.push(OutputRawfileWriteFailed{storeName});
            return false;
        }
        count++;
        return true;
    }
#endif
    if (checkFlags(Flags::Binary)) {
        if (checkFlags(Flags::Complex)) {
            for(size_t i=0; i<srcs.size(); i++) {
                Complex c = srcs[i].getC();
                outStream.write(reinterpret_cast<char*>(&c), sizeof(Complex));
            }
        } else {
            for(size_t i=0; i<srcs.size(); i++) {
                double r = srcs[i].getR();
                outStream.write(reinterpret_cast<char*>(&r), sizeof(double));
            }
        }
    } else {
        if (checkFlags(Flags::Complex)) {
            for(size_t i=0; i<srcs.size(); i++) {
                if (i==0) {
                    outStream << " " << count;
                }
                Complex c = srcs[i].getC();
                outStream << "\t" << c.real() << "," << c.imag() << "\n";
            }
        } else {
            for(size_t i=0; i<srcs.size(); i++) {
                if (i==0) {
                    outStream << " " << count;
                }
                double r = srcs[i].getR();
                outStream << "\t" << r << "\n";
            }
        }
    }
    if (outStream.fail()) {
        errors.push(OutputRawfileWriteFailed{fileName});
        return false;
    }
    count++;

    return true;
}

bool OutputRawfile::epilogue(ErrorConsumer& errors) {
#ifdef VACASK_SVCD
    if (svcd) {
        char err[512] = "";
        // The store closed; the raw file is where it would have been (a link
        // into svcdfs, which makes it from the store when it is read, or the
        // file itself, written now)
        auto ok = svcd_spice_close(svcd, err, sizeof err)==0;
        svcd = nullptr;
        if (!ok) {
            Simulator::wrn() << "Warning, " << storeName << ": " << err << "\n";
            errors.push(OutputRawfileWriteFailed{fileName});
        }
        return ok;
    }
#endif
    outStream.seekp(pointCountPos);
    outStream << count;
    outStream.seekp(0, std::ios_base::end);
    // ASCII plots are separated by a blank line (binary plots are not).
    if (!checkFlags(Flags::Binary)) {
        outStream << "\n";
    }

    // close() flushes the buffer, small files are only written here
    outStream.close();
    if (outStream.fail()) {
        errors.push(OutputRawfileWriteFailed{fileName});
        return false;
    }

    return true;
}

bool OutputRawfile::remove(Status& s) {
    std::error_code ec;
    if (std::filesystem::is_symlink(fileName, ec) || std::filesystem::exists(fileName, ec)) {
        std::filesystem::remove(fileName, ec);
    }
    if (std::filesystem::exists(storeName, ec)) {
        std::filesystem::remove_all(storeName, ec);
    }

    return true;
}

}
