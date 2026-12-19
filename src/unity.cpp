#include "vp.hpp"
#include <windows.h>
#include <stdexcept>

namespace vp {
namespace {
template<typename T> T api(const char* name) {
    auto address = GetProcAddress(reinterpret_cast<HMODULE>(base), name);
    if (!address) throw std::runtime_error(name);
    return reinterpret_cast<T>(address);
}
O typeOf(O o) {return obj(o,0);}
O findMethod(O type,const char* name,int argc) {
    static auto find=api<O(*)(O,const char*,int)>("il2cpp_class_get_method_from_name");
    static auto generic=api<bool(*)(O)>("il2cpp_method_is_generic");
    static auto next=api<O(*)(O,O*)>("il2cpp_class_get_methods");
    static auto methodName=api<const char*(*)(O)>("il2cpp_method_get_name");
    static auto count=api<uint32_t(*)(O)>("il2cpp_method_get_param_count");
    static auto parent=api<O(*)(O)>("il2cpp_class_get_parent");
    auto m=find(type,name,argc);
    if (!m || !generic(m)) return m;
    for (O c=type;c;c=parent(c)) {
        O iter=nullptr;
        while (O candidate=next(c,&iter))
            if (!generic(candidate) && count(candidate)==unsigned(argc) &&
                std::strcmp(methodName(candidate),name)==0) return candidate;
    }
    return nullptr;
}
O invokeImpl(O type,O instance,const char* name,std::initializer_list<O> args) {
    if (!type) return nullptr;
    static auto run=api<O(*)(O,O,O*,O*)>("il2cpp_runtime_invoke");
    static auto describe=api<void(*)(O,char*,int)>("il2cpp_format_exception");
    O method=findMethod(type,name,int(args.size()));
    if (!method) {log("Missing method %s/%zu",name,args.size()); return nullptr;}
    O exception=nullptr;
    std::array<O,16> copy{};
    if(args.size()>copy.size()) return nullptr;
    std::copy(args.begin(),args.end(),copy.begin());
    O result=run(method,instance,copy.data(),&exception);
    if (exception) {
        char message[512]{};
        describe(exception,message,sizeof message);
        log("%s failed: %s",name,message);
        return nullptr;
    }
    return result;
}
}
void put(O o,int off,O value) {
    static auto barrier=api<void(*)(O,O*,O)>("il2cpp_gc_wbarrier_set_field");
    barrier(o,&at<O>(o,off),value);
}
O newArray(O existing,int size) {
    static auto create=api<O(*)(O,uintptr_t)>("il2cpp_array_new_specific");
    return existing && size>=0 ? create(typeOf(existing),size) : nullptr;
}
O resize(O existing,int size,int stride,bool references) {
    if (!existing || len(existing)==size) return existing;
    O dst=newArray(existing,size);
    int common=std::min(size,len(existing));
    if (dst && common>0) {
        if (references) {
            for(int i=0;i<common;++i) setItem(dst,i,item(existing,i));
        } else std::memcpy(&item(dst,0),&item(existing,0),size_t(common)*stride);
    }
    return dst;
}
O construct(O exemplar) {
    static auto create=api<O(*)(O)>("il2cpp_object_new");
    if (!exemplar) return nullptr;
    auto result=create(typeOf(exemplar));
    invoke(result,".ctor");
    return result;
}
O str(const char* s) {
    static auto create=api<O(*)(const char*)>("il2cpp_string_new");
    return create(s);
}
std::string utf8(O s) {
    if (!s || at<int>(s,16)<=0) return {};
    const wchar_t* in=&at<wchar_t>(s,20);
    const int n=at<int>(s,16);
    int bytes=WideCharToMultiByte(CP_UTF8,0,in,n,nullptr,0,nullptr,nullptr);
    std::string result(bytes,'\0');
    WideCharToMultiByte(CP_UTF8,0,in,n,result.data(),bytes,nullptr,nullptr);
    return result;
}
O klass(const char* assembly,const char* ns,const char* type) {
    static auto domain=api<O(*)()>("il2cpp_domain_get");
    static auto open=api<O(*)(O,const char*)>("il2cpp_domain_assembly_open");
    static auto image=api<O(*)(O)>("il2cpp_assembly_get_image");
    static auto find=api<O(*)(O,const char*,const char*)>("il2cpp_class_from_name");
    O lib=open(domain(),assembly);
    return lib ? find(image(lib),ns,type) : nullptr;
}
O invoke(O o,const char* name,std::initializer_list<O> args) {
    return invokeImpl(typeOf(o),o,name,args);
}
O invokeStatic(O type,const char* name,std::initializer_list<O> args) {
    // Instantiate(Object, Scene) has the same arity as Instantiate(Object, Transform).
    if (type && !std::strcmp(name,"Instantiate") && args.size()==2)
        return fn<O(*)(O,O,O)>(addr::Object_Instantiate)(args.begin()[0],args.begin()[1],nullptr);
    return invokeImpl(type,nullptr,name,args);
}
O unbox(O boxed) {
    static auto get=api<O(*)(O)>("il2cpp_object_unbox");
    return boxed?get(boxed):nullptr;
}
int offset(O o,const char* name) {
    static auto find=api<O(*)(O,const char*)>("il2cpp_class_get_field_from_name");
    static auto location=api<size_t(*)(O)>("il2cpp_field_get_offset");
    O info=o?find(typeOf(o),name):nullptr;
    return info ? int(location(info)) : -1;
}
O field(O o,const char* name) {
    int off=offset(o,name);
    return off>=0?obj(o,off):nullptr;
}
O transform(O c) {return c?invoke(c,"get_transform"):nullptr;}
O clone(O c) {
    if (!c) return nullptr;
    auto parent=invoke(transform(c),"get_parent");
    return fn<O(*)(O,O,bool,O)>(addr::Object_InstantiateWithParent)(c,parent,false,nullptr);
}
void active(O c,bool enabled) {
    if(c) invoke(invoke(c,"get_gameObject"),"SetActive",{&enabled});
}
void scale(O c,float x,float y,float z) {
    V3 value{x,y,z};
    invoke(transform(c),"set_localScale",{&value});
}
void anchor(O c,float x,float y) {
    V2 value{x,y};
    invoke(transform(c),"set_anchoredPosition",{&value});
}
}
