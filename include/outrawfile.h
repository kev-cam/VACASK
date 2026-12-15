#ifndef __OUTRAWFILE_DEFINED
#define __OUTRAWFILE_DEFINED

#include "value.h"
#include "identifier.h"
#include "circuit.h"
#include "output.h"
#include "errorstack.h"
#include "flags.h"
#include <complex>
#include <vector>
#include <string>
#include <iostream>
#include "common.h"

// libsvcd's SPICE run writer (thirdparty/svcd), when built with it
struct svcd_spice;

namespace NAMESPACE {

enum class RawfileFlags {
    None = 0, 
    Binary = 1,  // ASCII otherwise
    Complex = 2, // Real otherwise
    Padded = 4,  // Unpadded otherwise
    Svcd = 8,    // A Super-VCD store, the raw file made from it when read
                 // (binary, real, a transient's points with time first)
};
DEFINE_FLAG_OPERATORS(RawfileFlags);

ERRORCLASS(OutputRawfileWriteFailed)
    std::string fileName;
    OutputRawfileWriteFailed(std::string fileName) : fileName(std::move(fileName)) {}
    std::string format() const { return "Failed to write file '" + fileName + "'."; }
END_ERRORCLASS(OutputRawfileWriteFailed);

class OutputRawfile : public Output, public FlagBase<RawfileFlags> {
public:
    OutputRawfile(const std::string& baseName, Output::SourcesList& sources, Flags f=Flags::Binary|Flags::Padded);
    ~OutputRawfile();

    // The format flags of the rawfile option's value: "ascii", "binary",
    // or "svcd" (binary, and a Super-VCD store where VACASK has libsvcd:
    // the points of an analysis against time or frequency, real or
    // complex; svcdPrologue decides)
    static Flags formatFlags(Id rawfile);
    // Whether VACASK was built with libsvcd
    static bool haveSvcd();

    bool prologue(ErrorConsumer& errors) override;
    bool addPoint(ErrorConsumer& errors) override;
    bool epilogue(ErrorConsumer& errors) override;
    bool remove(Status& s=Status::ignore) override;

private:
    bool svcdPrologue(ErrorConsumer& errors);
    std::string header(bool points) const;

    std::streampos pointCountPos;
    size_t count;
    std::string fileName;
    std::string storeName;
    ::svcd_spice* svcd;
    std::vector<double> row;
};

}

#endif
