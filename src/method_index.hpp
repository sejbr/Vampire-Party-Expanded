#pragma once
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace vp {

// Reads the metadata and the game's own registration tables before IL2CPP
// starts. No Unity calls or precomputed addresses are needed at this point.
class MethodIndex {
    using U16 = std::uint16_t;
    using U32 = std::uint32_t;
    using Ptr = std::uintptr_t;
    using Byte = unsigned char;
    using Name = std::string_view;
    static_assert(sizeof(Ptr)==8);
    static constexpr U32 missing = UINT32_MAX;

    // IL2CPP metadata v39, 16-bit type and generic-container indices and
    // 32-bit parameter indices. The on-disk tables have no row padding.
#pragma pack(push,1)
    struct Section { U32 offset, bytes, count; };
    struct Image { U32 name, assembly; U16 first; U32 count; Byte rest[22]; };
    struct Type {
        U32 name, ns;
        Byte flagsAndIndices[12];
        U32 field, method, event, property, nested;
        Byte otherStarts[12];
        U16 methods, properties, fields, events, children;
        Byte rest[14];
    };
    struct Method {
        U32 name;
        U16 owner, result;
        U32 returnToken, parameter;
        U16 generic;
        U32 token;
        U16 flags, impl, slot, argc;
    };
    struct Member { U32 name; Byte rest[6]; };
#pragma pack(pop)
    static_assert(sizeof(Image)==36 && sizeof(Type)==76 && sizeof(Method)==30);

    template<class T> static T read(const void* ptr) {
        T value;
        std::memcpy(&value,ptr,sizeof value);
        return value;
    }
    template<class T> struct Table {
        const Byte* data{};
        U32 size{};
        T operator[](U32 i) const {
            if(i>=size) throw std::runtime_error("Invalid IL2CPP table index");
            return read<T>(data+i*sizeof(T));
        }
    };

    struct Range {
        Ptr begin, end;
        bool code, writable;
        bool covers(Ptr p,size_t bytes) const {
            return begin<=p && p<end && bytes<=end-p;
        }
    };
    struct Module {
        Name name;
        U32 first, count, methods;
        Ptr pointers;
    };
    Ptr base, offsets{};
    std::vector<Range> ranges;
    std::vector<Byte> file;
    Table<char> strings;
    Table<Type> types;
    Table<Method> methods;
    Table<Member> parameters, fields;
    std::vector<U32> parents, entries;
    std::vector<Module> modules;

    template<class T> Table<T> table(U32 index) const {
        const auto s=read<Section>(file.data()+8+index*sizeof(Section));
        if(s.offset>file.size() || s.bytes>file.size()-s.offset ||
           s.bytes!=sizeof(T)*s.count)
            throw std::runtime_error("Unsupported IL2CPP metadata row layout");
        return {file.data()+s.offset,s.count};
    }
    Name name(U32 i) const {
        const auto p=reinterpret_cast<const char*>(strings.data);
        if(i>=strings.size || !std::memchr(p+i,0,strings.size-i))
            throw std::runtime_error("Invalid IL2CPP name");
        return p+i;
    }
    static void bounds(U32 first,U32 count,U32 limit) {
        if(count && (first>=limit || count>limit-first))
            throw std::runtime_error("Invalid IL2CPP ownership range");
    }
    void metadata(const std::filesystem::path& path) {
        std::ifstream input(path,std::ios::binary|std::ios::ate);
        const auto bytes=input.tellg();
        if(bytes<380 || bytes>256*1024*1024)
            throw std::runtime_error("Missing or invalid global-metadata.dat");
        file.resize(size_t(bytes));
        if(!input.seekg(0).read(reinterpret_cast<char*>(file.data()),file.size()) ||
           read<U32>(file.data())!=0xfab11baf || read<U32>(file.data()+4)!=39)
            throw std::runtime_error("Unsupported global-metadata.dat format");
        // The strings section counts strings, not bytes.
        const auto s=read<Section>(file.data()+8+2*sizeof(Section));
        if(s.offset>file.size() || s.bytes>file.size()-s.offset)
            throw std::runtime_error("Invalid IL2CPP string table");
        strings={file.data()+s.offset,s.bytes};
        methods=table<Method>(5);
        parameters=table<Member>(10);
        fields=table<Member>(11);
        const auto nested=table<U32>(15);
        types=table<Type>(19);
        const auto images=table<Image>(20);
        parents.resize(types.size,missing);
        U32 next=0;
        for(U32 i=0;i<images.size;++i) {
            const auto im=images[i];
            bounds(im.first,im.count,types.size);
            if(im.first!=next) throw std::runtime_error("Overlapping IL2CPP assemblies");
            Module mod{name(im.name),im.first,im.count,0,0};
            next+=im.count;
            for(U32 t=im.first;t<next;++t) {
                const auto type=types[t];
                bounds(type.method,type.methods,methods.size);
                bounds(type.field,type.fields,fields.size);
                bounds(type.nested,type.children,nested.size);
                mod.methods+=type.methods;
                for(U32 j=0;j<type.children;++j) {
                    U32 child=nested[type.nested+j];
                    if(child<im.first || child>=next || parents[child]!=missing)
                        throw std::runtime_error("Invalid nested IL2CPP type");
                    parents[child]=t;
                }
            }
            modules.push_back(mod);
        }
        if(modules.empty() || !types.size || next!=types.size)
            throw std::runtime_error("Incomplete IL2CPP assemblies");
    }

    static bool readable(Ptr p,Ptr end) {
        while(p<end) {
            MEMORY_BASIC_INFORMATION m{};
            if(!VirtualQuery(reinterpret_cast<const void*>(p),&m,sizeof m) ||
               m.State!=MEM_COMMIT || (m.Protect&(PAGE_NOACCESS|PAGE_GUARD))) return false;
            p=Ptr(m.BaseAddress)+m.RegionSize;
        }
        return true;
    }
    void sections() {
        if(!base || !readable(base,base+sizeof(IMAGE_DOS_HEADER)))
            throw std::runtime_error("Missing GameAssembly image");
        auto dos=reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if(dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<0 || dos->e_lfanew>0x100000 ||
           !readable(base,base+dos->e_lfanew+sizeof(IMAGE_NT_HEADERS64)))
            throw std::runtime_error("Invalid GameAssembly DOS header");
        auto nt=reinterpret_cast<const IMAGE_NT_HEADERS64*>(base+dos->e_lfanew);
        const auto size=nt->OptionalHeader.SizeOfImage;
        auto section=IMAGE_FIRST_SECTION(nt);
        const U32 count=nt->FileHeader.NumberOfSections;
        if(nt->Signature!=IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic!=IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
           count>96 || !readable(base,Ptr(section+count)))
            throw std::runtime_error("Invalid GameAssembly PE header");
        for(U32 i=0;i<count;++i) {
            const auto& s=section[i];
            if(!(s.Characteristics&IMAGE_SCN_MEM_READ) || (s.Characteristics&IMAGE_SCN_MEM_DISCARDABLE)) continue;
            Ptr start=base+s.VirtualAddress,end=start+s.Misc.VirtualSize;
            if(end>base+size || !readable(start,end)) throw std::runtime_error("Invalid GameAssembly section");
            ranges.push_back({start,end,bool(s.Characteristics&IMAGE_SCN_MEM_EXECUTE),
                              bool(s.Characteristics&IMAGE_SCN_MEM_WRITE)});
        }
    }
    bool contains(Ptr p,size_t n,bool code=false) const {
        for(const auto& r:ranges) if(r.code==code && r.covers(p,n)) return true;
        return false;
    }
    static Ptr ptr(Ptr p) {return read<Ptr>(reinterpret_cast<const void*>(p));}

    // Il2CppCodeRegistration contains a module count and pointer array.
    // Module order is independent of the image order in metadata.
    bool matchModules(Ptr array) {
        if(!contains(array,modules.size()*8)) return false;
        std::vector<Ptr> matched(modules.size());
        for(size_t i=0;i<modules.size();++i) {
            Ptr m=ptr(array+i*8);
            if(!contains(m,24)) return false;
            Ptr label=ptr(m), n=ptr(m+8), methodsTable=ptr(m+16);
            if(n>methods.size || (n && !contains(methodsTable,n*8))) return false;
            size_t j=0;
            for(;j<modules.size();++j) {
                const auto& mod=modules[j];
                if(mod.methods==n && contains(label,mod.name.size()+1) &&
                   !std::memcmp(reinterpret_cast<const void*>(label),mod.name.data(),mod.name.size()+1)) break;
            }
            if(j==modules.size() || matched[j]) return false;
            matched[j]=m;
        }
        for(size_t j=0;j<modules.size();++j) modules[j].pointers=ptr(matched[j]+16);
        return true;
    }
    void registration() {
        bool found=false;
        // IL2CPP emits both registration structures in read-only PE data.
        for(const auto& r:ranges) {
            if(r.code || r.writable) continue;
            for(Ptr p=r.begin;p+16<=r.end;p+=8) {
                Ptr count=ptr(p);
                if(count==modules.size() && matchModules(ptr(p+8))) {
                    if(found) throw std::runtime_error("Ambiguous IL2CPP code registration");
                    found=true;
                }
                // The field-offset and type-size tables are adjacent and
                // each has exactly one entry per managed type definition.
                if(count==types.size && p+32<=r.end && ptr(p+16)==count &&
                   contains(ptr(p+8),8*count) && contains(ptr(p+24),8*count)) {
                    if(offsets) throw std::runtime_error("Ambiguous IL2CPP field registration");
                    offsets=ptr(p+8);
                }
            }
        }
        if(!found || !offsets) throw std::runtime_error("GameAssembly registration does not match metadata");
        entries.reserve(methods.size);
        for(const auto& mod:modules) {
            for(U32 i=0;i<mod.methods;++i) {
                Ptr addr=ptr(mod.pointers+8*i);
                if(!addr) continue; // abstract or generic method
                if(!contains(addr,1,true)) throw std::runtime_error("Invalid IL2CPP method pointer");
                entries.push_back(U32(addr-base));
            }
        }
        std::sort(entries.begin(),entries.end());
    }

    const Module& module(Name assembly) const {
        const Module* result=nullptr;
        for(const auto& m:modules) if(m.name==assembly) {
            if(result) throw std::runtime_error("Ambiguous IL2CPP assembly");
            result=&m;
        }
        if(!result) throw std::runtime_error("Missing assembly "+std::string(assembly));
        return *result;
    }
    // Generated lambda names often contain a new decimal ordinal after a
    // rebuild. Only an explicit '#' accepts digits in that position.
    static bool suffix(Name& pattern,Name value) {
        while(!value.empty()) {
            if(pattern.empty()) return false;
            char c=pattern.back();
            pattern.remove_suffix(1);
            if(c=='#') {
                if(value.back()<'0' || value.back()>'9') return false;
                do { value.remove_suffix(1); }
                while(!value.empty() && value.back()>='0' && value.back()<='9');
            } else {
                if(value.back()!=c) return false;
                value.remove_suffix(1);
            }
        }
        return true;
    }
    bool matches(U32 id,Name full) const {
        for(;;) {
            auto t=types[id];
            if(!suffix(full,name(t.name))) return false;
            if(parents[id]==missing) {
                Name ns=name(t.ns);
                return ns.empty()?full.empty():(full.ends_with('.') && full.substr(0,full.size()-1)==ns);
            }
            if(!full.ends_with('+')) return false;
            full.remove_suffix(1);
            id=parents[id];
        }
    }
    U32 typeId(const Module& mod,Name full) const {
        U32 found=missing;
        for(U32 t=mod.first;t<mod.first+mod.count;++t) if(matches(t,full)) {
            if(found!=missing) throw std::runtime_error("Ambiguous type "+std::string(full));
            found=t;
        }
        if(found==missing) throw std::runtime_error("Missing type "+std::string(full));
        return found;
    }
    bool hasParameters(const Method& m,Name names) const {
        bounds(m.parameter,m.argc,parameters.size);
        for(U32 i=0;i<m.argc;++i) {
            if(i) {
                if(!names.starts_with(',')) return false;
                names.remove_prefix(1);
            }
            auto param=name(parameters[m.parameter+i].name);
            if(!names.starts_with(param)) return false;
            names.remove_prefix(param.size());
        }
        return names.empty();
    }
    U32 ordinal(U32 id,Name field,bool optional=false) const {
        auto t=types[id];
        U32 result=missing;
        for(U32 n=0;n<t.fields;++n) if(name(fields[t.field+n].name)==field) {
            if(result!=missing) throw std::runtime_error("Ambiguous field "+std::string(field));
            result=n;
        }
        if(result==missing && !optional) throw std::runtime_error("Missing field "+std::string(field));
        return result;
    }

public:
    MethodIndex(Ptr imageBase,const std::filesystem::path& metadataFile): base(imageBase) {
        metadata(metadataFile);
        sections();
        registration();
    }
    MethodIndex(const MethodIndex&)=delete;
    MethodIndex& operator=(const MethodIndex&)=delete;

    // Choose the correct calling convention from the actual method signature.
    int arity(const char* assembly,const char* fullClassName,const char* method,bool optional=false) const {
        const auto t=types[typeId(module(assembly),fullClassName)];
        int result=-1;
        for(U32 i=0;i<t.methods;++i) {
            const auto m=methods[t.method+i];
            if(name(m.name)!=method) continue;
            if(result!=-1) throw std::runtime_error(std::string("Ambiguous method ")+method);
            result=m.argc;
        }
        if(result<0 && !optional) throw std::runtime_error(std::string("Missing method ")+method);
        return result;
    }

    U32 find(const char* assembly,const char* fullClassName,const char* method,
             int argc,const char* paramNames=nullptr) const {
        const auto& mod=module(assembly);
        U32 result=0;
        // The method, not just its enclosing generated class, must match
        // uniquely across every type selected by the caller's pattern.
        for(U32 id=mod.first;id<mod.first+mod.count;++id) {
            if(!matches(id,fullClassName)) continue;
            auto t=types[id];
            for(U32 i=0;i<t.methods;++i) {
                const auto m=methods[t.method+i];
                Name pattern=method;
                if((argc>=0 && m.argc!=argc) || !suffix(pattern,name(m.name)) || !pattern.empty() ||
                   (paramNames && !hasParameters(m,paramNames))) continue;
                // Metadata method tokens are 1-based within each assembly.
                U32 row=m.token&0xffffff;
                if(m.owner!=id || (m.token>>24)!=6 || !row || row>mod.methods)
                    throw std::runtime_error("Invalid IL2CPP method token");
                Ptr address=ptr(mod.pointers+(row-1)*8);
                // Generic declarations such as Instantiate<T>(T original)
                // can duplicate a concrete signature but have no code slot.
                if(!address && m.generic!=UINT16_MAX) continue;
                if(!contains(address,1,true)) throw std::runtime_error(std::string("No native method body for ")+method);
                if(result) throw std::runtime_error(std::string("Ambiguous method ")+fullClassName+"."+method);
                result=U32(address-base);
            }
        }
        if(!result) throw std::runtime_error(std::string("Missing method ")+fullClassName+"."+method);
        return result;
    }
    bool validTarget(U32 rva,bool code) const {
        return contains(base+rva,code?1:sizeof(Ptr),code);
    }
    U32 endOf(U32 methodStart) const {
        auto next=std::upper_bound(entries.begin(),entries.end(),methodStart);
        if(next!=entries.begin() && *(next-1)==methodStart) {
            for(const auto& r:ranges) if(r.code && r.covers(base+methodStart,1))
                return next==entries.end() || base+*next>r.end ? U32(r.end-base) : *next;
        }
        throw std::runtime_error("Unknown IL2CPP method boundary");
    }
    bool hasField(const char* assembly,const char* fullClassName,const char* fieldName) const {
        return ordinal(typeId(module(assembly),fullClassName),fieldName,true)!=missing;
    }
    int fieldIndex(const char* assembly,const char* fullClassName,const char* fieldName) const {
        return int(ordinal(typeId(module(assembly),fullClassName),fieldName));
    }
    int fieldOffset(const char* assembly,const char* fullClassName,const char* fieldName) const {
        U32 id=typeId(module(assembly),fullClassName);
        U32 n=ordinal(id,fieldName);
        Ptr row=ptr(offsets+id*8);
        if(!contains(row,types[id].fields*4)) throw std::runtime_error("Invalid IL2CPP field table");
        return read<int>(reinterpret_cast<const void*>(row+n*4));
    }
};
} // namespace vp
