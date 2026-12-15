#pragma once
#include <sddl.h>
#include <wtsapi32.h>
#include <string>
#include <vector>

// Run only when constructing the service-side publisher. The editor has read access.
// If no interactive console can be identified the DSP still runs without telemetry.
inline bool meterSecurity(PSECURITY_DESCRIPTOR* out) noexcept {
 try {
  DWORD session=WTSGetActiveConsoleSessionId();
  if(session==0xffffffff)return false;
  auto field=[session](WTS_INFO_CLASS which) {
   LPWSTR buf=nullptr;
   DWORD bytes=0;
   std::wstring value;
   if(WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE,session,which,&buf,&bytes)){
    if(buf)value=buf;
    WTSFreeMemory(buf);
   }
   return value;
  };
  auto user=field(WTSUserName),domain=field(WTSDomainName);
  if(user.empty()||domain.empty())return false;
  auto account=domain+L"\\"+user;
  SID_NAME_USE type;
  BYTE sid[SECURITY_MAX_SID_SIZE];
  wchar_t name[512];
  DWORD len=sizeof(sid),nn=512;
  if(!LookupAccountNameW(nullptr,account.c_str(),sid,&len,name,&nn,&type)||type!=SidTypeUser)return false;
  LPWSTR text=nullptr;
  if(!ConvertSidToStringSidW(sid,&text))return false;
  std::wstring acl=L"D:(A;;GA;;;SY)(A;;GA;;;LS)(A;;GA;;;NS)(A;;GR;;;";
  acl+=text;
  LocalFree(text);
  acl+=L")";
  return ConvertStringSecurityDescriptorToSecurityDescriptorW(acl.c_str(),SDDL_REVISION_1,out,nullptr)!=FALSE;
 }catch(...){return false;}
}
