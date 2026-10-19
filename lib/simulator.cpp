#include <filesystem>
#include "simulator.h"
#include "anop.h"
#include "andcinc.h"
#include "andcxf.h"
#include "anac.h"
#include "anacxf.h"
#include "anacstb.h"
#include "anacsp.h"
#include "antran.h"
#include "annoise.h"
#include "anhb.h"
#include "anhbac.h"
#include "anhbnoise.h"
#include "anpss.h"
#include "anpac.h"
#include "anpnoise.h"
#include "solklu.h"
#ifdef SIM_HAVE_SUPERLU
#include "solsuperlu.h"
#endif
#include "libplatform.h"
#include "common.h"


namespace NAMESPACE { 

template<typename T> bool Simulator::registerAnalysis(Status& s) {
    Analysis::registerFactory(T::analysisId, T::create);
    return true;
}

class NullBuffer : public std::streambuf {
public:
    int overflow(int c) override { return c; }
};

static NullBuffer nullBuff; 
std::ostream Simulator::nullStream(&nullBuff);

SIM_CONSTINIT std::string Simulator::startupPath_;
SIM_CONSTINIT std::ostream* Simulator::out_ = &std::cout;
SIM_CONSTINIT std::ostream* Simulator::err_ = &std::cout;
SIM_CONSTINIT std::ostream* Simulator::dbg_ = &std::cout;
SIM_CONSTINIT std::ostream* Simulator::wrn_ = &std::cout;

SIM_CONSTINIT std::vector<std::string> Simulator::modulePath_;
SIM_CONSTINIT std::vector<std::string> Simulator::includePath_;

SIM_CONSTINIT bool Simulator::fileDebug_ = false;
SIM_CONSTINIT bool Simulator::noOutput_ = false;

SIM_CONSTINIT bool Simulator::setupDone_ = false;
SIM_CONSTINIT bool Simulator::setupOk_ = false;

SIM_CONSTINIT int Simulator::ncpu_ = 1;

void Simulator::setStreams(std::ostream& output, std::ostream& error, std::ostream& debug) {
    Simulator::out_ = &output;
    Simulator::err_ = &error;
    Simulator::dbg_ = &debug;
}

bool Simulator::setup(int ncpu, int blasNcpu, Status& s) {
    return setup("", "", ncpu, blasNcpu, s);
}

SIM_CONSTINIT Id Simulator::defaultTdSolverId = Id();
SIM_CONSTINIT Id Simulator::defaultSmsigSolverId = Id();
SIM_CONSTINIT Id Simulator::defaultHbSolverId = Id();
SIM_CONSTINIT Id Simulator::defaultQpsmsigSolverId = Id();

bool Simulator::setup(
    const std::string& moduleFilePathString, 
    const std::string& includeFilePathString, 
    int ncpu, 
    int blasNcpu, 
    Status& s
) {
    std::vector<std::string> modPathVec;
    std::vector<std::string> incPathVec;

    splitString(pathSeparator(), moduleFilePathString, modPathVec);
    splitString(pathSeparator(), includeFilePathString, incPathVec);

    modulePath_ = modPathVec;
    includePath_ = incPathVec;

    startupPath_ = std::filesystem::current_path().string();

#ifndef OPENMP_ENABLED
    // Without OpenMP nothing runs on more than one thread (the multithreaded
    // SuperLU backend is not built), so nCpu() must never exceed 1. Anything
    // that sizes or indexes per-thread data by it would otherwise go out of
    // bounds. Clamp first so everything below sees the effective count.
    if (ncpu>1) {
        // Report the clamp once, setup() can be called repeatedly
        static SIM_CONSTINIT bool clampReported = false;
        if (!clampReported) {
            wrn() << "Built without OpenMP, clamping CPU request of " << ncpu << " to 1.\n";
            clampReported = true;
        }
        ncpu = 1;
    }
#endif

    // Number of CPUs OpenMP offers, must be read before the OpenBLAS CPU count is set
    // because that changes what OpenMP reports. Read it only at the first call,
    // setup() can be called repeatedly.
    static const int detectedNcpu = openmpCpuCount();

    // CPU count (OpenMP), our parallel regions use it explicitly
    if (ncpu<=0) {
        // Autodetect CPU count
        ncpu_ = detectedNcpu;
    } else {
        ncpu_ = ncpu;
    }

    // CPU count (OpenBLAS), also sets OpenMP default thread count which OpenMP OpenBLAS follows
    if (blasNcpu>0) {
        setBlasCpuCount(blasNcpu);
    }

    // Registration runs once; later calls only refresh the paths above and
    // report the first call's result.
    if (setupDone_) {
        return setupOk_;
    }

    bool ok = true;
    ok &= registerAnalysis<OperatingPoint>(s);
    ok &= registerAnalysis<DCIncremental>(s);
    ok &= registerAnalysis<DCXF>(s);
    ok &= registerAnalysis<AC>(s);
    ok &= registerAnalysis<ACXF>(s);
    ok &= registerAnalysis<ACStb>(s);
    ok &= registerAnalysis<ACSP>(s);
    ok &= registerAnalysis<Noise>(s);
    ok &= registerAnalysis<Tran>(s);
    ok &= registerAnalysis<HB>(s);
    ok &= registerAnalysis<HBAC>(s);
    ok &= registerAnalysis<HBNoise>(s);
    ok &= registerAnalysis<PSS>(s);
    ok &= registerAnalysis<PAC>(s);
    ok &= registerAnalysis<PNoise>(s);

    // Register real and complex klu solver here
    ok &= RealSparseSolver::registerSolver<KluRealSparseSolver>();
    ok &= ComplexSparseSolver::registerSolver<KluComplexSparseSolver>();

#ifdef SIM_HAVE_SUPERLU
    // Register real and complex SuperLU_DIST solver (build-time optional)
    ok &= RealSparseSolver::registerSolver<SuperLURealSparseSolver>();
    ok &= ComplexSparseSolver::registerSolver<SuperLUComplexSparseSolver>();

    Simulator::defaultHbSolverId      = SuperLURealSparseSolver::solverId;
    Simulator::defaultQpsmsigSolverId = SuperLURealSparseSolver::solverId;
#else 
    Simulator::defaultHbSolverId      = KluRealSparseSolver::solverId;
    Simulator::defaultQpsmsigSolverId = KluRealSparseSolver::solverId;
#endif

    // Default solver when no solver is specified
    Simulator::defaultTdSolverId      = KluRealSparseSolver::solverId;
    Simulator::defaultSmsigSolverId   = KluRealSparseSolver::solverId;
    
    setupDone_ = true;
    setupOk_ = ok;
    return ok;
}

void Simulator::prependModulePath(std::vector<std::string>&& strVec){
    for(auto item : modulePath_) {
        strVec.push_back(std::move(item));
    }
    modulePath_ = std::move(strVec);
}

void Simulator::appendModulePath(std::vector<std::string>&& strVec){
    for(auto item : strVec) {
        modulePath_.push_back(std::move(item));
    }
}

void Simulator::prependIncludePath(std::vector<std::string>&& strVec){
    for(auto item : includePath_) {
        strVec.push_back(std::move(item));
    }
    includePath_ = std::move(strVec);
}

void Simulator::appendIncludePath(std::vector<std::string>&& strVec){
    for(auto item : strVec) {
        includePath_.push_back(std::move(item));
    }
}

}
