#include "method_index.hpp"
#include <cassert>
#include <iostream>

namespace {
using Bytes=std::vector<unsigned char>;
using U16=uint16_t;
using U32=uint32_t;
using Ptr=uintptr_t;

template<class T> void put(Bytes& b,size_t at,T x) {
    assert(at+sizeof x<=b.size());
    std::memcpy(b.data()+at,&x,sizeof x);
}
template<class F> void reject(F fn) {
    try { fn(); }
    catch(const std::runtime_error&){ return; }
    throw std::runtime_error("Unexpected resolution");
}

// A synthetic v39 image with one assembly, two generated nested classes,
// one field and four methods. No game files or loaded DLLs are needed.
struct Example {
    Bytes md=Bytes(1100), image=Bytes(0x5000);
    Ptr base=Ptr(image.data());
    std::filesystem::path path;
    U32 generatedMethod=0;
    static constexpr U32 strings=380,methods=680,fields=800,nested=812,types=820,images=1048;
    static constexpr char inner[]="Scope.Head+<>c__DisplayClass#_0";

    Example(U32 rva,int fieldOffset) {
        put(md,0,U32(0xfab11baf));
        put(md,4,U32(39));
        const auto table=[&](U32 n,U32 start,U32 width,U32 count) {
            put(md,8+12*n,start);
            put(md,12+12*n,width*count);
            put(md,16+12*n,count);
        };
        U32 bytes=0;
        const auto label=[&](const char* text) {
            U32 offset=bytes;
            bytes+=U32(std::strlen(text)+1);
            assert(strings+bytes<=methods);
            std::memcpy(md.data()+strings+offset,text,bytes-offset);
            return offset;
        };
        table(5,methods,30,4);
        table(11,fields,10,1);
        table(15,nested,4,2);
        table(19,types,76,3);
        table(20,images,36,1);
        put(md,images,label("A.dll"));
        put(md,images+10,U32(3));
        put(md,types,label("Head"));
        put(md,types+4,label("Scope"));
        put(md,types+52,U16(2)); // methods
        put(md,types+60,U16(2)); // nested
        put(md,types+76,label("<>c__DisplayClass7_0"));
        put(md,types+152,label("<>c__DisplayClass139_0"));
        put(md,types+76+56,U16(1)); // fields
        put(md,fields,label("score"));
        for(U32 i=1;i<=2;++i) {
            put(md,nested+4*(i-1),i);
            put(md,types+76*i+24,i+1); // method start
            put(md,types+76*i+52,U16(1)); // count
            put(md,methods+30*(i+1)+4,U16(i)); // owner
        }
        put(md,methods,label("Value"));
        put(md,methods+30,label("<Open>b__81_0"));
        generatedMethod=label("<Jump>b__0");
        put(md,methods+60,generatedMethod);
        put(md,methods+90,label("<Other>b__0"));
        for(U32 i=0;i<4;++i) {
            put(md,methods+16+30*i,U16(UINT16_MAX)); // non-generic method
            put(md,methods+18+30*i,U32(0x06000001+i));
        }
        table(2,strings,1,bytes);

        IMAGE_DOS_HEADER dos{};
        dos.e_magic=IMAGE_DOS_SIGNATURE;
        dos.e_lfanew=256;
        put(image,0,dos);
        IMAGE_NT_HEADERS64 nt{};
        nt.Signature=IMAGE_NT_SIGNATURE;
        nt.FileHeader.NumberOfSections=2;
        nt.FileHeader.SizeOfOptionalHeader=sizeof(IMAGE_OPTIONAL_HEADER64);
        nt.OptionalHeader.Magic=IMAGE_NT_OPTIONAL_HDR64_MAGIC;
        nt.OptionalHeader.SizeOfImage=U32(image.size());
        put(image,256,nt);
        IMAGE_SECTION_HEADER code{};
        code.VirtualAddress=0x1000;
        code.Characteristics=IMAGE_SCN_MEM_READ|IMAGE_SCN_MEM_EXECUTE;
        code.Misc.VirtualSize=0x1000;
        put(image,256+sizeof nt,code);
        IMAGE_SECTION_HEADER data{};
        data.VirtualAddress=0x2000;
        data.Characteristics=IMAGE_SCN_MEM_READ;
        data.Misc.VirtualSize=0x3000;
        put(image,256+sizeof nt+sizeof code,data);

        // Code registration, assembly and token-indexed pointer table.
        put(image,0x2200,Ptr(1));
        put(image,0x2208,base+0x2300);
        put(image,0x2300,base+0x2400);
        put(image,0x2400,base+0x2600);
        put(image,0x2408,Ptr(4));
        put(image,0x2410,base+0x2500);
        put(image,0x2500,base+0x1000);
        put(image,0x2508,base+0x1f00);
        put(image,0x2510,base+rva);
        put(image,0x2518,base+0x1f10);
        std::memcpy(image.data()+0x2600,"A.dll",6);
        // Field offsets and type-size tables.
        put(image,0x2700,Ptr(3));
        put(image,0x2708,base+0x2800);
        put(image,0x2710,Ptr(3));
        put(image,0x2718,base+0x2900);
        put(image,0x2808,base+0x2a00);
        put(image,0x2a00,fieldOffset);
        wchar_t tmp[MAX_PATH]{};
        if(!GetTempFileNameW(std::filesystem::temp_directory_path().c_str(),L"vpt",0,tmp))
            throw std::runtime_error("Failed to create test metadata file");
        path=tmp;
        store();
    }

    ~Example() { std::error_code ec; std::filesystem::remove(path,ec); }
    void store() {
        if(!std::ofstream(path,std::ios::binary).write(reinterpret_cast<const char*>(md.data()),md.size()))
            throw std::runtime_error("Failed to write test metadata");
    }
    void check(U32 rva,int fieldOffset) {
        vp::MethodIndex id(base,path);
        constexpr char exact[]="Scope.Head+<>c__DisplayClass7_0";
        assert(id.find("A.dll",inner,"<Jump>b__0",0)==rva);
        assert(id.find("A.dll",exact,"<Jump>b__0",0)==rva);
        assert(id.find("A.dll","Scope.Head+<>c__DisplayClass#_#","<Jump>b__#",0)==rva);
        assert(id.arity("A.dll",exact,"<Jump>b__0")==0);
        assert(id.arity("A.dll",exact,"Missing",true)==-1);
        reject([&]{id.arity("A.dll",exact,"Missing");});
        assert(id.hasField("A.dll",exact,"score") && !id.hasField("A.dll",exact,"other"));
        assert(id.find("A.dll","Scope.Head","<Open>b__#_0",0)==0x1f00);
        assert(id.endOf(0x1000)==rva && id.endOf(rva)==0x1f00);
        assert(id.fieldOffset("A.dll",exact,"score")==fieldOffset);
        reject([&]{id.find("A.dll",inner,"<Jump>b__0",1);});
        reject([&]{id.find("A.dll",inner,"Missing",0);});
        reject([&]{id.find("A.dll","Scope.Head","<Open>b__8_0",0);});
        reject([&]{id.find("A.dll","Scope.Head","#",0);});
        reject([&]{id.endOf(rva+1);});
        reject([&]{id.fieldOffset("A.dll",exact,"unknown");});
    }
};
}

int main() {
    Example first(0x1150,40);
    first.check(0x1150,40);
    // A generic overload with the same argument names has no code slot.
    std::memcpy(first.md.data()+Example::methods+30,first.md.data()+Example::methods,4);
    put(first.md,Example::methods+30+16,U16(0));
    put(first.image,0x2508,Ptr(0));
    first.store();
    vp::MethodIndex concrete(first.base,first.path);
    assert(concrete.find("A.dll","Scope.Head","Value",0)==0x1000);
    Example second(0x1d90,96);
    second.check(0x1d90,96);
    // The target is inspected, never called. A new parameter must not
    // hide a unique body, and multiple candidates must still be rejected.
    put(second.md,Example::methods+60+28,U16(6));
    second.store();
    {
        vp::MethodIndex changed(second.base,second.path);
        assert(changed.find("A.dll",Example::inner,"<Jump>b__0",-1)==0x1d90);
        reject([&]{changed.find("A.dll",Example::inner,"<Jump>b__0",5);});
    }
    put(second.md,Example::methods+60+28,U16(0));
    put(second.md,Example::methods+90,second.generatedMethod);
    second.store();
    reject([&]{
        vp::MethodIndex id(second.base,second.path);
        id.find("A.dll",Example::inner,"<Jump>b__0",0);
    });
    auto bad=[&]{vp::MethodIndex id(second.base,second.path);};
    std::memcpy(second.image.data()+0x2100,second.image.data()+0x2200,16);
    reject(bad); // ambiguous registration
    put(second.image,0x2100,Ptr(0));
    put(second.image,0x2200,Ptr(0));
    reject(bad); // missing registration
    put(second.image,0x2200,Ptr(1));
    put(second.image,0x2510,second.base+0x3000);
    reject(bad); // method outside executable section
    put(second.image,0x2510,second.base+0x1d90);
    put(second.md,8+5*12,U32(0xfffffff0));
    second.store();
    reject(bad); // malformed method section
    second.md.resize(32);
    second.store();
    reject(bad); // truncated file
    std::cout << "Relocation, generated names, field movement, ambiguity and invalid metadata checks passed\n";
}
