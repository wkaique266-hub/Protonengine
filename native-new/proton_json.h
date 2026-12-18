#pragma once
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cctype>
#include <stdexcept>
#include <limits>
namespace pj {
struct J {
 enum Type {Null,Bool,Num,Str,Arr,Obj} t=Null;
 bool b=false; double n=0; std::string s; std::vector<J> a; std::map<std::string,J> o;
 J()=default; J(bool x):t(Bool),b(x){} J(int x):t(Num),n(x){} J(double x):t(Num),n(x){} J(const char*x):t(Str),s(x){} J(std::string x):t(Str),s(std::move(x)){}
 static J array(){J x;x.t=Arr;return x;} static J object(){J x;x.t=Obj;return x;}
 const J& get(const std::string&k)const{static J nil;auto i=o.find(k);return i==o.end()?nil:i->second;}
 const J& at(size_t i)const{static J nil;return t==Arr&&i<a.size()?a[i]:nil;}
 J& operator[](const std::string&k){if(t!=Obj){*this=object();}return o[k];}
 double number(double d=0)const{return t==Num&&std::isfinite(n)?n:d;}
 int integer(int d=0)const{return t==Num&&std::isfinite(n)&&n>=-2147483647&&n<=2147483647?int(n):d;}
 std::string str(const std::string&d="")const{return t==Str?s:d;}
 bool boolean(bool d=false)const{return t==Bool?b:d;}
};
inline void utf8(std::string&s,unsigned c){if(c<=127)s+=char(c);else if(c<=2047){s+=char(192|(c>>6));s+=char(128|(c&63));}else if(c<=65535){s+=char(224|(c>>12));s+=char(128|((c>>6)&63));s+=char(128|(c&63));}else{s+=char(240|(c>>18));s+=char(128|((c>>12)&63));s+=char(128|((c>>6)&63));s+=char(128|(c&63));}}
struct Parser {
 const std::string& s;size_t i=0, count=0; explicit Parser(const std::string&x):s(x){}
 [[noreturn]] void bad(){throw std::runtime_error("JSON inválido");}
 void ws(){while(i<s.size()&&isspace((unsigned char)s[i]))i++;}
 bool eat(char c){ws();if(i<s.size()&&s[i]==c){i++;return true;}return false;}
 unsigned hex(){unsigned c=0;for(int q=0;q<4;q++){if(i>=s.size())bad();char x=s[i++];int v=x>='0'&&x<='9'?x-'0':x>='a'&&x<='f'?x-'a'+10:x>='A'&&x<='F'?x-'A'+10:-1;if(v<0)bad();c=(c<<4)|v;}return c;}
 std::string string(){if(!eat('"'))bad();std::string out;while(i<s.size()){unsigned char c=s[i++];if(c=='"')return out;if(c<32)bad();if(c!='\\'){out+=char(c);continue;}if(i>=s.size())bad();char x=s[i++];switch(x){case '"':case '\\':case '/':out+=x;break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;case 'b':out+='\b';break;case 'f':out+='\f';break;case 'u':{unsigned u=hex();if(u>=0xd800&&u<=0xdbff){if(i+2>s.size()||s[i++]!='\\'||s[i++]!='u')bad();unsigned b=hex();if(b<0xdc00||b>0xdfff)bad();u=0x10000+((u-0xd800)<<10)+b-0xdc00;}else if(u>=0xdc00&&u<=0xdfff)bad();utf8(out,u);break;}default:bad();}}bad();}
 J value(int depth=0){if(depth>64||++count>1000000)bad();ws();if(i>=s.size())bad();char c=s[i];if(c=='"')return J(string());
 if(eat('{')){J j=J::object();if(eat('}'))return j;do{auto k=string();if(!eat(':'))bad();j.o[k]=value(depth+1);}while(eat(','));if(!eat('}'))bad();return j;}
 if(eat('[')){J j=J::array();if(eat(']'))return j;do{j.a.push_back(value(depth+1));}while(eat(','));if(!eat(']'))bad();return j;}
 if(s.compare(i,4,"true")==0){i+=4;return J(true);}if(s.compare(i,5,"false")==0){i+=5;return J(false);}if(s.compare(i,4,"null")==0){i+=4;return J();}
 size_t start=i;if(c=='-')i++;if(i>=s.size())bad();if(s[i]=='0')i++;else{if(s[i]<'1'||s[i]>'9')bad();while(i<s.size()&&isdigit((unsigned char)s[i]))i++;}if(i<s.size()&&s[i]=='.'){i++;size_t t=i;while(i<s.size()&&isdigit((unsigned char)s[i]))i++;if(t==i)bad();}if(i<s.size()&&(s[i]=='e'||s[i]=='E')){i++;if(i<s.size()&&(s[i]=='+'||s[i]=='-'))i++;size_t t=i;while(i<s.size()&&isdigit((unsigned char)s[i]))i++;if(t==i)bad();}double n=strtod(s.substr(start,i-start).c_str(),nullptr);if(!std::isfinite(n))bad();return J(n);}
};
inline J parse(const std::string&s){Parser p(s);J j=p.value();p.ws();if(p.i!=s.size())p.bad();return j;}
inline void quote(std::string&out,const std::string&s){out+='"';for(unsigned char c:s){switch(c){case '"':out+="\\\"";break;case '\\':out+="\\\\";break;case '\n':out+="\\n";break;case '\r':out+="\\r";break;case '\t':out+="\\t";break;default:if(c<32){char b[8];snprintf(b,sizeof b,"\\u%04x",c);out+=b;}else out+=char(c);}}out+='"';}
inline void dumpTo(std::string&out,const J&j){switch(j.t){case J::Null:out+="null";break;case J::Bool:out+=j.b?"true":"false";break;case J::Num:{char b[64];snprintf(b,sizeof b,"%.17g",std::isfinite(j.n)?j.n:0);out+=b;break;}case J::Str:quote(out,j.s);break;case J::Arr:{out+='[';bool f=true;for(auto&v:j.a){if(!f)out+=',';f=false;dumpTo(out,v);}out+=']';break;}case J::Obj:{out+='{';bool f=true;for(auto&v:j.o){if(!f)out+=',';f=false;quote(out,v.first);out+=':';dumpTo(out,v.second);}out+='}';break;}}}
inline std::string dump(const J&j){std::string out;dumpTo(out,j);return out;}
}
