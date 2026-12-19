// Proton NAZ: small, bounded interpreter for a numerical Java/C++ syntax subset.
// No JVM/NDK compiler, native libraries, filesystem, networking or arbitrary calls.
#pragma once
namespace naz {
constexpr size_t maxSource=32768,maxCode=4096,maxVariables=128;
struct Token{std::string s;int line=1,col=1;double n=0;int kind=0;}; // 1 id, 2 number, 3 string
inline std::vector<Token> lex(const std::string&src){
 if(src.size()>maxSource)throw std::runtime_error("Arquivo acima de 32 KiB");
 std::vector<Token> t;size_t i=0;int l=1,c=1;
 auto take=[&](){char x=src[i++];if(x=='\n'){l++;c=1;}else c++;return x;};
 auto error=[&](const char*m){throw std::runtime_error("Linha "+std::to_string(l)+":"+std::to_string(c)+": "+m);};
 while(i<src.size()){if(t.size()>8192)error("Muitos tokens");char x=src[i];
  if(isspace((unsigned char)x)){take();continue;}
  if(src.compare(i,2,"//")==0){while(i<src.size()&&src[i]!='\n')take();continue;}
  if(src.compare(i,2,"/*")==0){take();take();while(i<src.size()&&src.compare(i,2,"*/"))take();if(i==src.size())error("Comentário não fechado");take();take();continue;}
  Token k;k.line=l;k.col=c;
  if(isalpha((unsigned char)x)||x=='_'){k.kind=1;while(i<src.size()&&(isalnum((unsigned char)src[i])||src[i]=='_'))k.s+=take();}
  else if(isdigit((unsigned char)x)||(x=='.'&&i+1<src.size()&&isdigit((unsigned char)src[i+1]))){k.kind=2;size_t st=i;char*end=nullptr;k.n=std::strtod(src.c_str()+i,&end);size_t e=end-src.c_str();if(e<=i||!std::isfinite(k.n))error("Número inválido");while(i<e)take();if(i<src.size()&&(src[i]=='f'||src[i]=='F'||src[i]=='d'||src[i]=='D'))take();k.s=src.substr(st,i-st);}
  else if(x=='"'){k.kind=3;take();while(i<src.size()&&src[i]!='"'){char a=take();if(a=='\n')error("Texto não fechado");if(a=='\\'&&i<src.size()){a=take();if(a=='n')a='\n';else if(a=='t')a='\t';}k.s+=a;if(k.s.size()>240)error("Texto muito longo");}if(i==src.size())error("Texto não fechado");take();}
  else{std::string p=src.substr(i,2);if(p=="=="||p=="!="||p=="<="||p==">="||p=="&&"||p=="||"||p=="+="||p=="-="||p=="*="||p=="/="||p=="++"||p=="--"){k.s+=take();k.s+=take();}else if(std::string("{}();,+-*/%<>=!.:").find(x)!=std::string::npos)k.s+=take();else error("Símbolo não suportado");}
  t.push_back(std::move(k));
 }t.push_back({"",l,c,0,0});return t;
}
enum Op{Push,Load,Store,Read,Add,Sub,Mul,Div,Mod,Neg,Not,Eq,Ne,Lt,Le,Gt,Ge,And,Or,Jump,Jz,Call,Pop,LogText,End};
struct Ins{Op op;int a=0,b=0,line=0;double v=0;};
enum Api{Translate,Rotate,SetPos,SetRot,SetScale,SetVel,Force,SetVisible,Log,Sin,Cos,Abs,Sqrt,Min,Max,Clamp,PX,PY,PZ,RX,RY,RZ,VX,VY,VZ,Mass,DT,Time,InputX,InputY,PIValue,SX,SY,SZ,Visible,HasPlayer,PlayerX,PlayerY,PlayerZ,PlayerDistance,Grounded,Sprinting,Crouched,MoveForward,LookAt,SetColor};
struct Spec{const char*name;int id,n;bool value;};
inline const Spec* spec(const std::string&name){
 static const Spec a[]={{"translate",Translate,3,false},{"rotate",Rotate,3,false},{"setPosition",SetPos,3,false},{"setRotation",SetRot,3,false},{"setScale",SetScale,3,false},{"setVelocity",SetVel,3,false},{"addForce",Force,3,false},{"setVisible",SetVisible,1,false},{"log",Log,1,false},{"print",Log,1,false},{"sin",Sin,1,true},{"cos",Cos,1,true},{"abs",Abs,1,true},{"sqrt",Sqrt,1,true},{"min",Min,2,true},{"max",Max,2,true},{"clamp",Clamp,3,true},{"positionX",PX,0,true},{"positionY",PY,0,true},{"positionZ",PZ,0,true},{"rotationX",RX,0,true},{"rotationY",RY,0,true},{"rotationZ",RZ,0,true},{"velocityX",VX,0,true},{"velocityY",VY,0,true},{"velocityZ",VZ,0,true},{"mass",Mass,0,true},{"deltaTime",DT,0,true},{"time",Time,0,true},{"inputX",InputX,0,true},{"inputY",InputY,0,true},{"scaleX",SX,0,true},{"scaleY",SY,0,true},{"scaleZ",SZ,0,true},{"isVisible",Visible,0,true},{"hasPlayer",HasPlayer,0,true},{"playerX",PlayerX,0,true},{"playerY",PlayerY,0,true},{"playerZ",PlayerZ,0,true},{"distanceToPlayer",PlayerDistance,0,true},{"isGrounded",Grounded,0,true},{"isSprinting",Sprinting,0,true},{"isCrouching",Crouched,0,true},{"moveForward",MoveForward,1,false},{"lookAt",LookAt,3,false},{"setColor",SetColor,3,false}};
 for(auto&v:a)if(name==v.name)return &v;return nullptr;
}
struct Program{std::vector<Ins> init,start,update,stop;std::vector<std::string> strings;int variables=0;};
class Compiler{
 std::vector<Token> t;size_t i=0;int depth=0;Program p;std::vector<Ins>*out;std::map<std::string,int> globals,vars;std::string delta="dt";bool inFunction=false;
 const Token& token(int offset=0){return t[std::min(t.size()-1,i+size_t(offset))];}
 bool is(const char*s){return token().s==s&&token().kind!=3;}
 bool eat(const char*s){if(!is(s))return false;i++;return true;}
 [[noreturn]] void fail(const std::string&s){throw std::runtime_error("Linha "+std::to_string(token().line)+":"+std::to_string(token().col)+": "+s);}
 void need(const char*s){if(!eat(s))fail(std::string("Esperado '")+s+"'");}
 std::string id(){if(token().kind!=1)fail("Identificador esperado");return t[i++].s;}
 void emit(Op op,int a=0,int b=0,double v=0){if(out->size()>=maxCode)fail("Código muito longo");out->push_back({op,a,b,token().line,v});}
 int branch(Op op){int n=out->size();emit(op);return n;}
 void patch(int n){(*out)[n].a=out->size();}
 struct Depth{int &d;Depth(int&v):d(v){if(++d>64)throw std::runtime_error("Aninhamento acima de 64");}~Depth(){--d;}};
 bool type(){return is("float")||is("double")||is("int")||is("long")||is("bool")||is("boolean");}
 void modifiers(){while(is("public")||is("private")||is("protected")||is("static")||is("final")||is("const"))i++;}
 int slot(std::string n,bool decl){if(n==delta||n=="dt"||n=="deltaTime"||n=="PI"||n=="true"||n=="false")fail("Nome reservado: "+n);auto&map=inFunction?vars:globals;
  auto f=map.find(n);if(decl){if(f!=map.end())fail("Variável repetida: "+n);if(p.variables>=int(maxVariables))fail("Muitas variáveis");int k=p.variables++;map[n]=k;return k;}
  if(f!=map.end())return f->second;auto g=globals.find(n);if(g!=globals.end())return g->second;fail("Variável desconhecida: "+n);
 }
 int prec(){if(is("||"))return 1;if(is("&&"))return 2;if(is("==")||is("!="))return 3;if(is("<")||is(">")||is("<=")||is(">="))return 4;if(is("+")||is("-"))return 5;if(is("*")||is("/")||is("%"))return 6;return 0;}
 void expr(int min=1){Depth d(depth);
  if(eat("-")){expr(7);emit(Neg);}else if(eat("!")){expr(7);emit(Not);}else if(eat("+"))expr(7);
  else if(eat("(")){expr();need(")");}
  else if(token().kind==2){emit(Push,0,0,token().n);i++;}
  else if(token().kind==1){std::string n=id();if(n=="Math"&&eat("."))n=id();
   if(eat("(")){auto api=spec(n);if(!api||!api->value)fail("Função numérica não disponível: "+n);for(int j=0;j<api->n;j++){if(j)need(",");expr();}need(")");emit(Call,api->id,api->n);}
   else if(n=="true"||n=="false")emit(Push,0,0,n=="true"?1:0);
   else if(n==delta||n=="dt"||n=="deltaTime")emit(Read,DT);
   else if(n=="PI")emit(Push,0,0,3.141592653589793);
   else emit(Load,slot(n,false));
  }else fail("Expressão esperada");
  while(prec()>=min){int pr=prec();auto op=token().s;i++;if(op=="&&"){int skip=branch(Jz);expr(pr+1);emit(Not);emit(Not);int done=branch(Jump);patch(skip);emit(Push,0,0,0);patch(done);}
   else if(op=="||"){int right=branch(Jz);emit(Push,0,0,1);int done=branch(Jump);patch(right);expr(pr+1);emit(Not);emit(Not);patch(done);}
   else{expr(pr+1);Op o=op=="+"?Add:op=="-"?Sub:op=="*"?Mul:op=="/"?Div:op=="%"?Mod:op=="=="?Eq:op=="!="?Ne:op=="<"?Lt:op=="<="?Le:op==">"?Gt:Ge;emit(o);}
  }
 }
 void assignment(bool terminator=true){modifiers();if(type()){i++;auto n=id();int k=slot(n,true);if(eat("="))expr();else emit(Push,0,0,0);emit(Store,k);}
  else{auto n=id();if(eat("(")){auto a=spec(n);if(!a)fail("API não disponível: "+n);if((a->id==Log)&&token().kind==3){int k=p.strings.size();p.strings.push_back(token().s);i++;need(")");emit(LogText,k);}else{for(int j=0;j<a->n;j++){if(j)need(",");expr();}need(")");emit(Call,a->id,a->n);if(a->value)emit(Pop);}}
   else{int k=slot(n,false);if(eat("=")){expr();emit(Store,k);}else if(eat("++")){emit(Load,k);emit(Push,0,0,1);emit(Add);emit(Store,k);}else if(eat("--")){emit(Load,k);emit(Push,0,0,1);emit(Sub);emit(Store,k);}else{auto op=token().s;if(op!="+="&&op!="-="&&op!="*="&&op!="/=")fail("Atribuição esperada");i++;emit(Load,k);expr();emit(op=="+="?Add:op=="-="?Sub:op=="*="?Mul:Div);emit(Store,k);}}}
  if(terminator)need(";");
 }
 void stmt(){Depth d(depth);
  if(eat("{")){while(!eat("}")){if(token().s.empty())fail("Bloco não fechado");stmt();}return;}
  if(eat(";"))return;
  if(eat("if")){need("(");expr();need(")");int j=branch(Jz);stmt();if(eat("else")){int k=branch(Jump);patch(j);stmt();patch(k);}else patch(j);return;}
  if(eat("while")){int start=out->size();need("(");expr();need(")");int j=branch(Jz);stmt();emit(Jump,start);patch(j);return;}
  if(eat("for")){need("(");if(!eat(";"))assignment();int from=out->size();if(!is(";"))expr();else emit(Push,0,0,1);need(";");int j=branch(Jz);int skip=branch(Jump),inc=out->size();if(!is(")"))assignment(false);need(")");emit(Jump,from);patch(skip);stmt();emit(Jump,inc);patch(j);return;}
  if(eat("return")){need(";");emit(End);return;}assignment();
 }
 void member(){modifiers();if(eat("void")){std::string name=id();need("(");auto*dest=name=="start"||name=="onStart"?&p.start:name=="update"||name=="onUpdate"?&p.update:name=="stop"||name=="onStop"?&p.stop:nullptr;if(!dest)fail("Use start(), update(float dt) ou stop()");if(!dest->empty())fail("Função repetida: "+name);delta="dt";if(!eat(")")){if(dest!=&p.update||!type())fail("Parâmetro não suportado");i++;delta=id();need(")");}inFunction=true;vars.clear();out=dest;need("{");while(!eat("}")){if(token().s.empty())fail("Função não fechada");stmt();}emit(End);inFunction=false;out=&p.init;delta="dt";}
  else if(type()){assignment();}else fail("Declare uma variável ou função start/update/stop");
 }
public:
 explicit Compiler(const std::string&s):t(lex(s)),out(&p.init){}
 Program compile(){modifiers();bool cls=eat("class")||eat("struct");if(cls){id();need("{");while(!eat("}")){if(eat("public")||eat("private")||eat("protected")){if(eat(":"))continue;i--;}member();}eat(";");}else while(!token().s.empty())member();if(!token().s.empty())fail("Código após o fim da classe");if(p.start.empty()&&p.update.empty()&&p.stop.empty())fail("Crie start() ou update(float dt)");emit(End);return std::move(p);}
};
struct Context{Obj&object;float dt,time,ix,iy;std::vector<std::string>*logs=nullptr;V3 playerPos{};bool hasPlayer=false,grounded=false,sprinting=false,crouched=false;};
inline bool execute(const Program&p,const std::vector<Ins>&code,std::vector<double>&vars,Context&c,int&budget,std::string&error){
 if(code.empty())return true;
 std::array<double,128> stack{};int n=0,pc=0,local=1600,line=0;auto&o=c.object;
 auto bad=[&](const char*s){error="Linha "+std::to_string(line)+": "+s;return false;};
 auto push=[&](double x){if(n>=int(stack.size())||!std::isfinite(x)||fabs(x)>1e12)throw std::runtime_error("Pilha ou valor fora do limite");stack[n++]=x;};
 auto pop=[&](){if(!n)throw std::runtime_error("Pilha vazia");return stack[--n];};
 auto read=[&](int id)->double{switch(id){case PX:return o.p.x;case PY:return o.p.y;case PZ:return o.p.z;case RX:return o.rot.x;case RY:return o.rot.y;case RZ:return o.rot.z;case VX:return o.vel.x;case VY:return o.vel.y;case VZ:return o.vel.z;case Mass:return bodyMass(o);case DT:return c.dt;case Time:return c.time;case InputX:return c.ix;case InputY:return c.iy;case SX:return o.s.x;case SY:return o.s.y;case SZ:return o.s.z;case Visible:return o.visible;case HasPlayer:return c.hasPlayer;case PlayerX:return c.playerPos.x;case PlayerY:return c.playerPos.y;case PlayerZ:return c.playerPos.z;case PlayerDistance:return c.hasPlayer?sqrt(dot(c.playerPos-o.p,c.playerPos-o.p)):1000000.;case Grounded:return c.hasPlayer&&c.grounded;case Sprinting:return c.hasPlayer&&c.sprinting;case Crouched:return c.hasPlayer&&c.crouched;default:return 0;}};
 auto say=[&](std::string s){if(c.logs&&c.logs->size()<8)c.logs->push_back(std::move(s));};
 auto safe=[](double x){return float(std::max(-10000.,std::min(10000.,x)));};
 try{while(pc>=0&&pc<int(code.size())){if(--budget<0||--local<0)return bad("Limite de instruções");const auto&v=code[pc++];line=v.line;
  switch(v.op){case Push:push(v.v);break;case Load:push(vars.at(v.a));break;case Store:vars.at(v.a)=pop();break;case Read:push(read(v.a));break;case Neg:push(-pop());break;case Not:push(!pop());break;case Pop:pop();break;
   case Jump:pc=v.a;break;case Jz:if(!pop())pc=v.a;break;case End:return true;case LogText:say(p.strings.at(v.a));break;
   case Call:{double a[3]={};for(int j=v.b-1;j>=0;j--)a[j]=pop();V3 q{safe(a[0]),safe(a[1]),safe(a[2])};
    switch(v.a){case Translate:o.p=o.p+q;o.p={safe(o.p.x),safe(o.p.y),safe(o.p.z)};break;case Rotate:o.rot=o.rot+q;o.rot={safe(o.rot.x),safe(o.rot.y),safe(o.rot.z)};break;case SetPos:o.p=q;break;case SetRot:o.rot=q;break;case SetScale:o.s={std::max(.001f,fabsf(q.x)),std::max(.001f,fabsf(q.y)),std::max(.001f,fabsf(q.z))};break;case SetVel:o.vel=q;break;case Force:if(o.physics=="dynamic"&&!playerBody(o))o.vel=o.vel+q*(c.dt/bodyMass(o));break;case SetVisible:o.visible=a[0]!=0;break;case MoveForward:{auto d=transform(typeRot(o.kind,o.rot),{0,0,-1});auto p=o.p+d*safe(a[0]);o.p={safe(p.x),safe(p.y),safe(p.z)};break;}case LookAt:{V3 d=q-o.p;float h=hypotf(d.x,d.z);if(h>.0001f||fabsf(d.y)>.0001f){if(h>.0001f)o.rot.y=atan2f(-d.x,-d.z)*180/PI;o.rot.x=o.kind>=7&&o.kind<=10?atan2f(d.y,h)*180/PI:0;}break;}case SetColor:o.tint={clamp(q.x,0,1),clamp(q.y,0,1),clamp(q.z,0,1),1};o.tintCustom=true;break;case Log:say(std::to_string(a[0]));break;case Sin:push(sin(a[0]));break;case Cos:push(cos(a[0]));break;case Abs:push(fabs(a[0]));break;case Sqrt:if(a[0]<0)return bad("Raiz negativa");push(sqrt(a[0]));break;case Min:push(std::min(a[0],a[1]));break;case Max:push(std::max(a[0],a[1]));break;case Clamp:push(std::max(a[1],std::min(a[2],a[0])));break;default:push(read(v.a));break;}break;}
   default:{double b=pop(),a=pop();switch(v.op){case Add:push(a+b);break;case Sub:push(a-b);break;case Mul:push(a*b);break;case Div:if(fabs(b)<1e-12)return bad("Divisão por zero");push(a/b);break;case Mod:if(fabs(b)<1e-12)return bad("Divisão por zero");push(fmod(a,b));break;case Eq:push(a==b);break;case Ne:push(a!=b);break;case Lt:push(a<b);break;case Le:push(a<=b);break;case Gt:push(a>b);break;case Ge:push(a>=b);break;default:return bad("Instrução desconhecida");}break;}}
 }return true;}catch(const std::exception&e){error="Linha "+std::to_string(line)+": "+e.what();return false;}
}
inline std::string starter(bool java){return java?
"public class Script {\n    float speed = 45.0f;\n\n    public void start() {\n        log(\"Java NAZ iniciado\");\n    }\n\n    public void update(float dt) {\n        rotate(0, speed * dt, 0);\n    }\n}\n":
"float speed = 45.0f;\n\nvoid start() {\n    log(\"C++ NAZ iniciado\");\n}\n\nvoid update(float dt) {\n    rotate(0, speed * dt, 0);\n}\n";}
inline J document(const std::string&lang,const std::string&source){J j=J::object();j["format"]="proton-naz";j["version"]=1;j["language"]=lang;j["source"]=source;return j;}
inline bool readDocument(const std::string&path,std::string&lang,std::string&source,std::string&error){
 try{auto bytes=pio::read(path,196608);if(bytes.empty())throw std::runtime_error("Arquivo vazio ou não encontrado");auto j=pj::parse(pio::asString(bytes));
  lang=j.get("language").str();source=j.get("source").str();if(j.get("format").str()!="proton-naz"||j.get("version").integer()!=1||(lang!="java"&&lang!="cpp")||j.get("source").t!=J::Str||source.size()>maxSource)throw std::runtime_error("Formato NAZ inválido");
  return true;
 }catch(const std::exception&e){error=e.what();return false;}
}
}
