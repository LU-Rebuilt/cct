#include "cct/cct.h"
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace fs=std::filesystem;
using Error=std::runtime_error;
using Buffer=std::vector<std::uint8_t>;

Buffer read(const fs::path& path) {
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    auto n=f.tellg();
    if (n<=0 || n>INT32_MAX) throw Error("missing, empty or too large: "+path.string());
    Buffer bytes(static_cast<size_t>(n));
    if (!f.seekg(0).read(reinterpret_cast<char*>(bytes.data()),n)) throw Error("read failed: "+path.string());
    return bytes;
}

void check(const fs::path& path,bool replace) {
    if (fs::exists(path) && (!replace || !fs::is_regular_file(path)))
        throw Error("output exists: "+path.string()+" (use --replace for files)");
}

void save(const fs::path& path,cct::Bytes bytes,bool replace) {
    if (path.has_parent_path()) fs::create_directories(path.parent_path());
    auto temp=path;
    temp+=".tmp-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    if (fs::exists(temp)) throw Error("temporary output exists");
    try {
        std::ofstream out(temp,std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());
        out.close();
        if (!out) throw Error("write failed: "+path.string());
        check(path,replace);
        fs::rename(temp,path);
    } catch (...) {
        std::error_code ec;
        fs::remove(temp,ec);
        throw;
    }
}

int main(int argc,char** argv) try {
    const std::string usage="cct build MODEL.lxf[ml] --client DIR [--output FILE.hkx | --output-dir DIR]\n"
        "cct inspect FILE.hkx\nBoth accept --report FILE.json, --timings and --replace";
    if (argc==2 && std::string(argv[1])=="--help") { std::cout<<usage<<'\n'; return 0; }
    if (argc<3) throw Error(usage);
    std::string op=argv[1];
    bool build=op=="build",replace=false,timings=false;
    if (!build && op!="inspect") throw Error(usage);
    fs::path source=argv[2],client,output,dir,report;
    for (int i=3;i<argc;++i) {
        std::string flag=argv[i];
        auto value=[&]() {
            if (++i==argc || std::string(argv[i]).starts_with("--")) throw Error("missing value for "+flag);
            return fs::path(argv[i]);
        };
        if (flag=="--replace") replace=true;
        else if (flag=="--timings") timings=true;
        else if (flag=="--report") report=value();
        else if (build && flag=="--client") client=value();
        else if (build && flag=="--output") output=value();
        else if (build && flag=="--output-dir") dir=value();
        else throw Error("unknown option "+flag);
    }
    auto start=std::chrono::steady_clock::now();
    auto input=read(source);
    auto destination=[&](const fs::path& p,const char* extension) {
        if (p.extension()!=extension || (fs::exists(p) && fs::equivalent(source,p)))
            throw Error("expected separate output with extension "+std::string(extension));
        check(p,replace);
    };
    if (!report.empty()) destination(report,".json");
    cct::Result result;
    if (build) {
        if (client.empty() || (!output.empty() && !dir.empty())) throw Error(usage);
        if (output.empty()) output=(dir.empty()?source.parent_path():dir)/source.filename().replace_extension(".hkx");
        destination(output,".hkx");
        auto db=client/"res"/"brickdb.zip";
        if (!fs::exists(db)) db=client/"brickdb.zip";
        result=cct::build(input,read(db));
        save(output,result.hkx,replace);
    } else result.stats=cct::inspect(input);
    auto& s=result.stats;
    std::ostringstream json;
    json<<"{\"bodies\":"<<s.bodies<<",\"boxes\":"<<s.boxes<<",\"spheres\":"<<s.spheres
        <<",\"moppTrees\":"<<s.trees<<",\"moppBytes\":"<<s.code_bytes<<",\"otherShapes\":"<<s.other_shapes;
    if (build) json<<",\"parts\":"<<result.parts<<",\"warning\":\"Experimental fixed lists without MOPP. Native behavior unverified.\"";
    if (timings) json<<",\"elapsedMs\":"<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
    json<<"}\n";
    auto text=json.str();
    if (!report.empty()) save(report,{reinterpret_cast<const uint8_t*>(text.data()),text.size()},replace);
    std::cout<<text;
    return 0;
} catch (const std::exception& e) {
    std::cerr<<"cct: "<<e.what()<<'\n';
    return 1;
}
