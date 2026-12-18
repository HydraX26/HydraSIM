// 32-bit helper between HydraPLANT and classic S7-PLCSIM V5.x through Siemens' S7ProSim COM object.
// Late bound, so no Siemens header or type library is needed to build it.
// Lines on stdin: CONNECT | R Q byte bit X|B|W|D | W I byte bit X|B|W|D value | QUIT
#include <windows.h>
#include <oleauto.h>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace {
IDispatch* prosim=nullptr;

std::string hex(long code){std::ostringstream s;s<<"0x"<<std::hex<<static_cast<unsigned long>(code);return s.str();}

// Arguments are given in natural order; IDispatch wants them reversed.
void call(const wchar_t* name,std::vector<VARIANT> args,VARIANT* result=nullptr){
    if(!prosim)throw std::string("not connected");
    LPOLESTR member=const_cast<LPOLESTR>(name);DISPID id=0;
    HRESULT hr=prosim->GetIDsOfNames(IID_NULL,&member,1,LOCALE_USER_DEFAULT,&id);
    if(FAILED(hr))throw std::string("S7ProSim has no method, error ")+hex(hr);
    std::vector<VARIANT> reversed(args.rbegin(),args.rend());
    DISPPARAMS params{reversed.data(),nullptr,static_cast<UINT>(reversed.size()),0};
    EXCEPINFO info{};UINT bad=0;
    hr=prosim->Invoke(id,IID_NULL,LOCALE_USER_DEFAULT,DISPATCH_METHOD,&params,result,&info,&bad);
    if(hr==DISP_E_EXCEPTION)hr=info.scode?info.scode:hr;
    SysFreeString(info.bstrSource);SysFreeString(info.bstrDescription);SysFreeString(info.bstrHelpFile);
    if(FAILED(hr)){
        if(static_cast<unsigned long>(hr)==0x80040211UL)throw std::string("S7ProSim is not connected; start S7-PLCSIM and download the program");
        if(static_cast<unsigned long>(hr)==0x80040212UL)throw std::string("the simulated CPU is powered off");
        throw std::string("S7ProSim error ")+hex(hr);
    }
}
VARIANT longArg(long v){VARIANT a;VariantInit(&a);a.vt=VT_I4;a.lVal=v;return a;}

void connect(){
    if(prosim)return;
    CLSID clsid{};
    if(FAILED(CLSIDFromProgID(L"S7wspsmx.S7ProSim.1",&clsid))&&FAILED(CLSIDFromProgID(L"S7wspsmx.S7ProSim",&clsid)))
        throw std::string("S7ProSim is not installed (S7-PLCSIM V5.x)");
    const HRESULT hr=CoCreateInstance(clsid,nullptr,CLSCTX_ALL,IID_IDispatch,reinterpret_cast<void**>(&prosim));
    if(FAILED(hr)){prosim=nullptr;throw std::string("cannot create S7ProSim, error ")+hex(hr);}
    try{
        call(L"Connect",{});
        call(L"SetScanMode",{longArg(1)}); // continuous scan
        VARIANT state;VariantInit(&state);call(L"GetState",{},&state);VariantClear(&state);
    }catch(...){prosim->Release();prosim=nullptr;throw;}
}
void disconnect(){
    if(!prosim)return;
    try{call(L"Disconnect",{});}catch(const std::string&){}
    prosim->Release();prosim=nullptr;
}

std::string run(const std::string& line){
    std::istringstream s(line);std::string verb;s>>verb;
    if(verb=="CONNECT"){connect();return "OK";}
    char area=0,size=0;long byte=0,bit=0;
    if(!(s>>area>>byte>>bit>>size))throw std::string("bad request");
    const long type=size=='X'?1:size=='B'?2:size=='W'?3:size=='D'?4:0;
    if(!type||byte<0||bit<0||bit>7)throw std::string("bad address");
    if(verb=="R"&&area=='Q'){
        VARIANT data;VariantInit(&data);VARIANT out;VariantInit(&out);out.vt=VT_BYREF|VT_VARIANT;out.pvarVal=&data;
        call(L"ReadOutputPoint",{longArg(byte),longArg(bit),longArg(type),out});
        long long value=0;
        switch(data.vt){
            case VT_BOOL:value=data.boolVal!=VARIANT_FALSE;break;
            case VT_UI1:value=data.bVal;break;
            case VT_I2:value=data.iVal;break;
            case VT_UI2:value=data.uiVal;break;
            case VT_I4:case VT_INT:value=data.lVal;break;
            case VT_UI4:case VT_UINT:value=data.ulVal;break;
            default:VariantClear(&data);throw std::string("unexpected data type from S7ProSim");
        }
        VariantClear(&data);return "OK "+std::to_string(value);
    }
    if(verb=="W"&&area=='I'){
        long long value=0;if(!(s>>value))throw std::string("bad value");
        VARIANT data;VariantInit(&data);
        if(size=='X'){data.vt=VT_BOOL;data.boolVal=value?VARIANT_TRUE:VARIANT_FALSE;}
        else if(size=='B'){data.vt=VT_UI1;data.bVal=static_cast<BYTE>(value);}
        else if(size=='W'){data.vt=VT_I2;data.iVal=static_cast<SHORT>(value);}
        else{data.vt=VT_I4;data.lVal=static_cast<LONG>(value);}
        call(L"WriteInputPoint",{longArg(byte),longArg(bit),data});
        return "OK";
    }
    throw std::string("unknown request");
}
}

int main(){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    std::ios::sync_with_stdio(false);
    std::string line;
    while(std::getline(std::cin,line)){
        if(!line.empty()&&line.back()=='\r')line.pop_back();
        if(line=="QUIT")break;
        try{std::cout<<run(line)<<std::endl;}
        catch(const std::string& why){std::cout<<"ERR "<<why<<std::endl;}
        MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE))DispatchMessageW(&m);
    }
    disconnect();
    CoUninitialize();
    return 0;
}
