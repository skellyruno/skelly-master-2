#pragma once
#include "BrainRules.h"
#include <iomanip>
#include <locale>
#include <sstream>
namespace masterlab {
// Explicit, portable descriptor only. No captured audio or filenames stored.
inline std::string encodeReferenceProfile(const BrainReference& r){
 if(!validBrainReference(r)||!validMasterCharacter(r.character))return {};
 std::ostringstream o;o.imbue(std::locale::classic());o<<std::setprecision(17)<<"SKELL_MASTER_PROFILE 1\n"<<r.rate<<' '<<r.seconds<<' '<<r.integrated<<'\n';for(auto v:r.shares)o<<v<<' ';auto c=r.character;o<<'\n'<<c.seconds<<' '<<c.lufs<<' '<<c.crestDb<<' '<<c.sidePercent<<' '<<c.spreadDb<<' '<<c.peak<<'\n';return o.str();
}
inline BrainReference decodeReferenceProfile(const std::string& text){
 if(text.empty()||text.size()>4096)return {};std::istringstream i(text);i.imbue(std::locale::classic());std::string magic;int version=0;BrainReference r;if(!(i>>magic>>version)||magic!="SKELL_MASTER_PROFILE"||version!=1)return {};
 if(!(i>>r.rate>>r.seconds>>r.integrated))return {};for(auto& v:r.shares)if(!(i>>v))return {};auto& c=r.character;if(!(i>>c.seconds>>c.lufs>>c.crestDb>>c.sidePercent>>c.spreadDb>>c.peak))return {};i>>std::ws;if(!i.eof())return {};r.valid=c.valid=true;if(!validBrainReference(r)||!validMasterCharacter(c)||r.seconds>60||c.seconds>60)return {};return r;
}
}
