// Host-side check of the hook logic against a fake GL (no device needed):
//   g++ -std=c++20 -O1 -Iinclude -Ivendor tests/fake_gl_test.cpp -o /tmp/fake_gl_test -ldl && /tmp/fake_gl_test
#include "../src/GlHooks.cpp"
#include <array>
#include <cstdio>
#include <map>
#include <thread>
#include <vector>
#include <string>
namespace pl::memory { int hook(FuncPtr, FuncPtr, FuncPtr*, HookPriority) { return -1; } bool unhook(FuncPtr, FuncPtr) { return false; } }

using namespace buffers;
// ---------------- fake GL ----------------
namespace fake {
using G = buffers::GLenum;
std::map<std::string,int> calls;
int curProgram=0, active=0, drawFbo=0, readFbo=0, rb=0, readBuffer=0x8CE0, nextTex=100, nextFbo=10;
int bound[32];
unsigned lastDepthFormat=0; int blendOn=1, colorMaskOn=1, colorClears=0; std::vector<int> castFbos; int shadowPassVal=0; int shadowDraws=0, shadowDrawFbo=-1, shadowDrawVp=0, shadowTexAtDraw=-1; int depthFunc=0x0203, depthMask=0, scissorOn=1, depthTest=1, polyOff=0; int vp[4]={0,0,2400,1200}; int scBox[4]={0,0,2400,1200}; float depthRange[2]={0.0f,1.0f}; std::vector<std::array<int,4>> cascadeScissors; std::vector<std::array<int,4>> cascadeViewports; int scissorAtDraw=-1;

int sceneTexSamples=0; bool fboComplete=true; int progUnit[24][2]; std::vector<unsigned char> scanBuf; int readPixelsCalls=0, mapCalls=0, ptPassX=0, ptDraws=0, scanDraws=0; float lightU[4][4]; int cullOn=1, cullAtPtDraw=-1; int ptVp[6][2]; int ptVpN=0;  int att1Tex=0, drawBufCount=0; G drawBuf[2]={0x8CE0,0}; int blend1=1, blendiCalls=0, clearBufCalls=0, interfaceOutputs[24]={}; bool mrtMarker[24]={}; int dataPassVal=0, dataDraws=0, dataDrawFbo=-1, dataDrawVp=0, dataDrawBlend=-1, dataClears=0, dataSamplerSeen=-1; // [prog][kind]
int drawSeenUnit3=-1, drawSeenUnit7=-1; int errorOnce=0; float vpM[16]; float lastVP[16]; int vpUploads=0;
#define C(n) ++calls[n]
void GetIntegerv(G p, int* v){ C("GetIntegerv");
  switch(p){case 0x8B8D:*v=curProgram;break;case 0x84E0:*v=0x84C0+active;break;case 0x8069:*v=bound[active];break;
  case 0x8CA6:*v=drawFbo;break;case 0x8CAA:*v=readFbo;break;case 0x8CA7:*v=rb;break;case 0x0BA2:for(int i=0;i<4;i++)v[i]=vp[i];break;
  case 0x0C10:for(int i=0;i<4;i++)v[i]=scBox[i];break;case 0x0C02:*v=readBuffer;break;case 0x0B74:*v=depthFunc;break;case 0x0B72:*v=depthMask;break;case 0x80A9:*v=0;break;case 0x8825:*v=drawBuf[0]?drawBuf[0]:0x8CE0;break;case 0x8826:*v=drawBuf[1];break;default:*v=0;} }
unsigned char IsEnabled(G c){C("IsEnabled"); return c==0x0C11?scissorOn:(c==0x0B71?depthTest:(c==0x8037?polyOff:(c==0x0BE2?blendOn:(c==0x0B44?cullOn:0))));}
void Enable(G c){C("Enable"); if(c==0x0C11)scissorOn=1; if(c==0x0B71)depthTest=1; if(c==0x8037)polyOff=1; if(c==0x0BE2)blendOn=1; if(c==0x0B44)cullOn=1;}
void Disable(G c){C("Disable"); if(c==0x0C11)scissorOn=0; if(c==0x0B71)depthTest=0; if(c==0x8037)polyOff=0; if(c==0x0BE2)blendOn=0; if(c==0x0B44)cullOn=0;}
G GetError(){return 0;}
void ActiveTexture(G t){C("ActiveTexture");active=t-0x84C0;} void BindTexture(G,unsigned t){C("BindTexture");bound[active]=t;}
void GetTexLevelParameteriv(G,int,G p,int*v){C("GetTexLevelParameteriv"); *v = p==0x1000?2400:(p==0x1001?1200:0x8058);}
void GetRenderbufferParameteriv(G,G,int*v){C("GetRbParam");*v=0;} void BindRenderbuffer(G,unsigned r){C("BindRenderbuffer");rb=r;}
void GetFramebufferAttachmentParameteriv(G,G a,G p,int*v){C("GetFbAttach"); if(a==0x8CE1){ *v = p==0x8CD0?(att1Tex?0x1702:0):(p==0x8CD1?att1Tex:0); return; } *v = p==0x8CD0?0x1702:(p==0x8CD1?7:0);}
G CheckFramebufferStatus(G){C("CheckFramebufferStatus");return fboComplete?0x8CD5:0x8CD6;}
void GenTextures(int n,unsigned*t){C("GenTextures");for(int i=0;i<n;i++)t[i]=nextTex++;} void DeleteTextures(int,const unsigned*){C("DeleteTextures");}
void TexParameteri(G,G,int){C("TexParameteri");} void TexImage2D(G,int,int,int,int,int,G,G,const void*){C("TexImage2D");} void TexStorage2D(G,int,G f,int,int){C("TexStorage2D"); if(f==0x81A5||f==0x81A6||f==0x8CAC) lastDepthFormat=f;}
void GenFramebuffers(int n,unsigned*f){C("GenFramebuffers");for(int i=0;i<n;i++)f[i]=nextFbo++;}
void FramebufferTexture2D(G,G a,G,unsigned t,int){C("FramebufferTexture2D"); if(a==0x8CE1) att1Tex=(int)t;}
void BindFramebuffer(G t,unsigned f){C("BindFramebuffer"); if(t==0x8CA8||t==0x8D40)readFbo=f; if(t==0x8CA9||t==0x8D40)drawFbo=f;}
void BlitFramebuffer(int,int,int,int,int,int,int,int,unsigned,G){C("BlitFramebuffer");}
int GetUniformLocation(unsigned p,const char*n){C("GetUniformLocation");
  if(p==7){ if(!strcmp(n,"ShadowPass")) return 500; if(!strcmp(n,"s_ShadowMap")) return 501; if(!strcmp(n,"ShadowRes")) return 502; return -1; }
  if(p==8){ if(!strcmp(n,"ShadowTransparentPass")) return 510; if(!strcmp(n,"ShadowRes")) return 502; return -1; }   // transparent caster
  if(p==10){ if(!strcmp(n,"ShadowPass")) return 530; if(!strcmp(n,"ShadowRes")) return 502; if(!strcmp(n,"ShadowCull")) return 531; if(!strcmp(n,"GameTimeOfDay")) return 532; if(!strcmp(n,"u_model")) return 533; return -1; }   // terrain caster with culling
  if(p==11){ if(!strcmp(n,"ShadowPass")) return 540; if(!strcmp(n,"s_ShadowMap")) return 501; return -1; }   // Minecraft native program: ShadowPass + s_ShadowMap, no ShadowRes
  if(p==15){ if(!strcmp(n,"PrevViewProj")) return 550; if(!strcmp(n,"u_viewProj")) return 551; if(!strcmp(n,"s_PrevSceneDepthBuffer")) return 552; return -1; }   // prev depth + PrevViewProj receiver
  if(p==18){ if(!strcmp(n,"PrevViewProj")) return 570; if(!strcmp(n,"u_proj")) return 571; if(!strcmp(n,"u_view")) return 572; return -1; }   // no u_viewProj: proj * view
  if(p==20){ if(!strcmp(n,"DataPass")) return 580; if(!strcmp(n,"s_PrevDataBuffer")) return 581; return -1; }   // DataPass writer + prev data reader
  if(p==22){ if(!strcmp(n,"DataPass")) return 580; if(!strcmp(n,"PointLight0")) return 600; if(!strcmp(n,"PointLight1")) return 601; if(!strcmp(n,"PointLight2")) return 602; if(!strcmp(n,"PointLight3")) return 603; if(!strcmp(n,"PointShadowPass")) return 604; if(!strcmp(n,"s_PointShadow")) return 605; if(!strcmp(n,"CameraPosition")) return 606; if(!strcmp(n,"u_proj")) return 611; if(!strcmp(n,"u_view")) return 612; if(!strcmp(n,"u_model")) return 533; if(!strcmp(n,"GameTimeOfDay")) return 532; return -1; }   // point light consumer
  if(p==21){ if(!strcmp(n,"s_PrevDataBuffer")) return 581; return -1; }   // reader only
  if(p==9){ if(!strcmp(n,"ShadowRes")) return 502; if(!strcmp(n,"s_ShadowMap")) return 501; if(!strcmp(n,"s_ShadowAll")) return 511; if(!strcmp(n,"s_ShadowColor")) return 512; return -1; }   // receiver
  int k=!strcmp(n,"s_ScreenBuffer")?0:(!strcmp(n,"s_SceneDepthBuffer")?1:-1); return (k>=0&&progUnit[p][k]>=0)?(int)(p*2+k):-1;}
float settingsX=0.0f, settingsY=0.0f;
float modelM[16]; float timeOfDay=0.0f; float cullZ=1.0f;
void GetUniformfv(unsigned,int loc,float*v){C("GetUniformfv");
  if(loc==533){ for(int i=0;i<16;i++) v[i]=modelM[i]; return; }
  if(loc==606){ v[0]=100; v[1]=64; v[2]=200; v[3]=1; return; }
  if(loc==611){ for(int i=0;i<16;i++) v[i]=0; v[0]=2; v[5]=3; v[10]=-1; v[11]=-1; v[14]=-0.2f; return; }
  if(loc==612){ for(int i=0;i<16;i++) v[i]=0; v[0]=v[5]=v[10]=v[15]=1; return; }
  if(loc==571){ for(int i=0;i<16;i++) v[i]=0; v[0]=2; v[5]=3; v[10]=1; v[15]=1; return; }
  if(loc==572){ for(int i=0;i<16;i++) v[i]=0; v[0]=v[5]=v[10]=v[15]=1; v[12]=5; return; }
  if(loc==551){ for(int i=0;i<16;i++) v[i]=vpM[i]; return; }
  if(loc==531){ v[0]=64.0f; v[1]=400.0f; v[2]=cullZ; v[3]=0.0f; return; }
  if(loc==532){ v[0]=timeOfDay; v[1]=v[2]=v[3]=0.0f; return; }
  v[0]=(loc==502)?settingsX:0.0f; v[1]=(loc==502)?settingsY:0.0f; v[2]=v[3]=0.0f;}   // ShadowRes: x = size, y = depth bits
void GetUniformiv(unsigned p,int loc,int*v){C("GetUniformiv"); if(loc==552){*v=7;return;} if(loc==581){*v=9;return;} if(loc==605){*v=11;return;} if(loc==501){*v=4;return;} if(loc==511){*v=5;return;} if(loc==512){*v=6;return;} *v=progUnit[p][loc-(int)(p*2)];}
void DrawElements(G,int,G,const void*){C("DrawElements"); if(dataPassVal==2) ++scanDraws; if(ptPassX>0){ ++ptDraws; cullAtPtDraw=cullOn; if(ptVpN<6){ ptVp[ptVpN][0]=vp[0]; ptVp[ptVpN][1]=vp[1]; ++ptVpN; } } if(dataPassVal){ ++dataDraws; dataDrawFbo=drawFbo; dataDrawVp=vp[2]; dataDrawBlend=blendOn; } dataSamplerSeen=bound[9]; drawSeenUnit3=bound[3]; drawSeenUnit7=bound[7]; if(shadowPassVal){++shadowDraws; scissorAtDraw=scissorOn; cascadeScissors.push_back({scBox[0],scBox[1],scBox[2],scBox[3]}); cascadeViewports.push_back({vp[0],vp[1],vp[2],vp[3]}); castFbos.push_back(drawFbo); shadowDrawFbo=drawFbo; shadowDrawVp=vp[2]; shadowTexAtDraw=bound[4];}}
void UniformMatrix4fv(int loc,int,unsigned char,const float*m){C("UniformMatrix4fv"); if(loc==550||loc==570){ for(int i=0;i<16;i++) lastVP[i]=m[i]; ++vpUploads; }}
void Uniform4f(int loc,float x,float y,float z,float w){C("Uniform4f"); if(loc==500||loc==510||loc==530||loc==540) shadowPassVal=(int)x; if(loc==580) dataPassVal=(int)x; if(loc==604) ptPassX=(int)x; if(loc>=600&&loc<=603){ lightU[loc-600][0]=x; lightU[loc-600][1]=y; lightU[loc-600][2]=z; lightU[loc-600][3]=w; }}
void GenBuffers(int n,unsigned*b){C("GenBuffers"); for(int i=0;i<n;i++) b[i]=77;} void BindBuffer(G,unsigned){C("BindBuffer");} void BufferData(G,long,const void*,G){C("BufferData");}
void ReadPixels(int,int,int,int,G,G,void*){C("ReadPixels"); ++readPixelsCalls;} void* MapBufferRange(G,long,long,unsigned){C("MapBufferRange"); ++mapCalls; return scanBuf.data();} unsigned char UnmapBuffer(G){C("UnmapBuffer"); return 1;}
void Viewport(int a,int b,int c,int d){C("Viewport"); vp[0]=a;vp[1]=b;vp[2]=c;vp[3]=d;}
void Clear(unsigned){C("Clear"); if(drawFbo>=10&&drawFbo<1000&&dataPassVal==0) ++dataClears;} void ClearDepthf(float){C("ClearDepthf");} void DepthMask(unsigned char m){C("DepthMask"); depthMask=m;}
void DepthFunc(G f){C("DepthFunc"); depthFunc=f;} void DrawBuffers(int n,const G*b){C("DrawBuffers"); drawBufCount=n; drawBuf[0]=b[0]; drawBuf[1]=n>1?b[1]:0;}
void PolygonOffset(float,float){C("PolygonOffset");}
void GetFloatv(G p,float*v){C("GetFloatv"); v[0]=1.0f; if(p==0x0C22){ v[1]=v[2]=v[3]=0.5f; } if(p==0x0B70){ v[0]=depthRange[0]; v[1]=depthRange[1]; } }
void Scissor(int x,int y,int w,int h){C("Scissor"); scBox[0]=x;scBox[1]=y;scBox[2]=w;scBox[3]=h;} void DepthRangef(float n,float f){C("DepthRangef"); depthRange[0]=n;depthRange[1]=f;}   // only the colour clear value has 4 components
void ColorMask(unsigned char,unsigned char,unsigned char,unsigned char){C("ColorMask");} void ClearColor(float,float,float,float){C("ClearColor");} void GetBooleanv(G,unsigned char*v){C("GetBooleanv"); for(int i=0;i<4;i++) v[i]=(unsigned char)colorMaskOn;}
void ReadBuffer(G b){C("ReadBuffer");readBuffer=b;} void DrawArrays(G,int,int){} void DrawElementsInstanced(G,int,G,const void*,int){} void DrawArraysInstanced(G,int,int,int){}
void UseProgram(unsigned p){C("UseProgram");curProgram=p;} void LinkProgram(unsigned){} void DeleteProgram(unsigned){}
void DeleteFramebuffers(int,const unsigned*){} void DeleteRenderbuffers(int,const unsigned*){}
}
static int fails=0;
#define CHECK(c) do{ if(!(c)){ std::printf("FAIL line %d: %s\n",__LINE__,#c); ++fails; } }while(0)
static void* fakeCtx=(void*)0x1234;
int main(){
  using namespace buffers;
  for(auto&p:fake::progUnit){p[0]=-1;p[1]=-1;}
  fake::progUnit[5][0]=3; fake::progUnit[6][0]=-1;
  Gl& r=real;
  r.BindFramebuffer=fake::BindFramebuffer; r.FramebufferTexture2D=fake::FramebufferTexture2D; r.DrawElements=fake::DrawElements; r.DrawArrays=fake::DrawArrays;
  r.DrawElementsInstanced=fake::DrawElementsInstanced; r.DrawArraysInstanced=fake::DrawArraysInstanced; r.GenTextures=fake::GenTextures; r.DeleteTextures=fake::DeleteTextures;
  r.BindTexture=fake::BindTexture; r.TexParameteri=fake::TexParameteri; r.TexImage2D=fake::TexImage2D; r.ReadBuffer=fake::ReadBuffer; r.TexStorage2D=fake::TexStorage2D; r.ActiveTexture=fake::ActiveTexture; r.GenFramebuffers=fake::GenFramebuffers;
  r.BlitFramebuffer=fake::BlitFramebuffer; r.CheckFramebufferStatus=fake::CheckFramebufferStatus; r.GetUniformLocation=fake::GetUniformLocation; r.GetUniformiv=fake::GetUniformiv; r.GetUniformfv=fake::GetUniformfv;
  r.GetIntegerv=fake::GetIntegerv; r.IsEnabled=fake::IsEnabled; r.Enable=fake::Enable; r.Disable=fake::Disable; r.GetError=fake::GetError;
  r.GetTexLevelParameteriv=fake::GetTexLevelParameteriv; r.GetRenderbufferParameteriv=fake::GetRenderbufferParameteriv; r.BindRenderbuffer=fake::BindRenderbuffer;
  r.GetFramebufferAttachmentParameteriv=fake::GetFramebufferAttachmentParameteriv; r.UseProgram=fake::UseProgram; r.LinkProgram=fake::LinkProgram; r.DeleteProgram=fake::DeleteProgram;
  r.DeleteFramebuffers=fake::DeleteFramebuffers; r.DeleteRenderbuffers=fake::DeleteRenderbuffers;
  r.GetBooleanv=fake::GetBooleanv; r.ColorMask=fake::ColorMask; r.ClearColor=fake::ClearColor; r.Uniform4f=fake::Uniform4f; r.UniformMatrix4fv=fake::UniformMatrix4fv; r.Viewport=fake::Viewport; r.Clear=fake::Clear; r.ClearDepthf=fake::ClearDepthf; r.DepthMask=fake::DepthMask; r.DepthFunc=fake::DepthFunc; r.DrawBuffers=fake::DrawBuffers; r.PolygonOffset=fake::PolygonOffset; r.GetFloatv=fake::GetFloatv; r.Scissor=fake::Scissor; r.DepthRangef=fake::DepthRangef; r.GenBuffers=fake::GenBuffers; r.BindBuffer=fake::BindBuffer; r.BufferData=fake::BufferData; r.ReadPixels=fake::ReadPixels; r.MapBufferRange=fake::MapBufferRange; r.UnmapBuffer=fake::UnmapBuffer;
  gGetCurrentContext=[]()->void*{return fakeCtx;}; gActive=true;
  fake::drawFbo=2; fake::readFbo=2; fake::active=0;
  for(int i=0;i<32;i++)fake::bound[i]=0;

  // game: bind white at unit 3, use program 6 (no samplers)
  activeTextureDetour(0x84C0+3); bindTextureDetour(0x0DE1,77); activeTextureDetour(0x84C0+0);
  useProgramDetour(6);
  drawElementsDetour(4,6,0x1403,nullptr); // warm-up
  fake::calls.clear();
  for(int i=0;i<500;i++) drawElementsDetour(4,6,0x1403,nullptr);
  std::printf("plain program: %d GL gets over 500 draws (expect 0)\n",fake::calls["GetIntegerv"]);
  CHECK(fake::calls["GetIntegerv"]==0 && fake::calls["GetUniformLocation"]==0);

  // program using screen buffer
  useProgramDetour(5);
  fake::calls.clear();
  drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(fake::drawSeenUnit3!=77 && fake::drawSeenUnit3>=100);     // our texture was bound during the draw
  CHECK(fake::bound[3]==77 && fake::active==0);                    // restored afterwards
  CHECK(fake::calls["BlitFramebuffer"]==1);
  std::printf("first capture draw: Check=%d FbAttach=%d Blit=%d\n",fake::calls["CheckFramebufferStatus"],fake::calls["GetFbAttach"],fake::calls["BlitFramebuffer"]);
  // steady state: next frames
  auto frameEnd=[&]{ gFrame.fetch_add(1); syncFrame(state()); };
  frameEnd(); fake::calls.clear();
  for(int f=0;f<10;f++){ for(int i=0;i<200;i++) drawElementsDetour(4,6,0x1403,nullptr); frameEnd(); }
  std::printf("steady state, 10 frames x200 draws: Check=%d FbAttach=%d TexLevel=%d Blit=%d GetInteger=%d\n",fake::calls["CheckFramebufferStatus"],fake::calls["GetFbAttach"],fake::calls["GetTexLevelParameteriv"],fake::calls["BlitFramebuffer"],fake::calls["GetIntegerv"]);
  CHECK(fake::calls["CheckFramebufferStatus"]==0 && fake::calls["GetFbAttach"]==0 && fake::calls["BlitFramebuffer"]==10);
  CHECK(fake::bound[3]==77 && fake::active==0);

  // teardown: framebuffer deleted -> epoch bump -> re-probe; incomplete FBO must skip the blit
  fake::fboComplete=false; unsigned f=2; deleteFramebuffersDetour(1,&f);
  fake::calls.clear(); frameEnd(); drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(fake::calls["BlitFramebuffer"]==0 && fake::calls["CheckFramebufferStatus"]==1);
  CHECK(fake::drawSeenUnit3!=77 && fake::drawSeenUnit3>=100);       // no copy: our 1x1 fallback, never the game's own texture
  CHECK(fake::bound[3]==77 && fake::active==0);                      // and the game's binding is restored afterwards
  fake::fboComplete=true; deleteFramebuffersDetour(1,&f); frameEnd(); fake::calls.clear(); drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(fake::calls["BlitFramebuffer"]==1);

  // read buffer of a framebuffer object is NONE (the thumbnail pass): copy anyway, with the read buffer forced and restored
  fake::readBuffer=0; deleteFramebuffersDetour(1,&f); frameEnd(); fake::calls.clear(); drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(fake::calls["BlitFramebuffer"]==1 && fake::calls["ReadBuffer"]==2 && fake::readBuffer==0); fake::readBuffer=0x8CE0;
  // default framebuffer whose read buffer is not BACK -> still skipped
  fake::drawFbo=0; fake::readFbo=0; fake::readBuffer=0; gGetCurrentSurface=[](int)->void*{return (void*)1;}; frameEnd(); fake::calls.clear(); drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(fake::calls["BlitFramebuffer"]==0); fake::drawFbo=2; fake::readFbo=2; fake::readBuffer=0x8CE0; gGetCurrentSurface=nullptr;
  // default framebuffer without a surface -> skip
  fake::drawFbo=0; gGetCurrentSurface=[](int)->void*{return nullptr;}; frameEnd(); fake::calls.clear(); drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(fake::calls["BlitFramebuffer"]==0); fake::drawFbo=2; gGetCurrentSurface=nullptr;

  // relink moves the sampler to unit 4
  fake::progUnit[5][0]=4; fake::bound[4]=88; frameEnd();
  linkProgramDetour(5); fake::calls.clear(); drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(fake::calls["BlitFramebuffer"]==1 && fake::bound[4]==88);

  // a missing UseProgram hook is detected and tracking falls back to queries
  fake::curProgram=6; // game switched program behind our back
  for(int i=0;i<2100;i++) drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(state().tr.bad);
  fake::curProgram=5; fake::progUnit[5][0]=4; fake::calls.clear(); frameEnd(); drawElementsDetour(4,6,0x1403,nullptr);
  CHECK(fake::calls["BlitFramebuffer"]==1);
  { state().tr=Track{}; fake::curProgram=5; fake::active=0; fake::bound[3]=77; fake::drawFbo=2; fake::readFbo=2; useProgramDetour(5); activeTextureDetour(0x84C0); bindTextureDetour(0x0DE1,0); activeTextureDetour(0x84C0+3); bindTextureDetour(0x0DE1,77); activeTextureDetour(0x84C0); fake::progUnit[5][0]=3; fake::bound[4]=0; deleteFramebuffersDetour(1,&f); fake::calls.clear();
    for(int fr=0;fr<10;fr++){ for(int i=0;i<200;i++) drawElementsDetour(4,6,0x1403,nullptr); frameEnd(); }
    int tot=0; for(auto&kv:fake::calls) tot+=kv.second;
    std::printf("AFTER sampler program, 10 frames x200 draws: total GL calls=%d (GetIntegerv=%d)\n",tot,fake::calls["GetIntegerv"]); }

  // ---------------- shadow pass ----------------
  { state().sh=Shadow{}; state().tr=Track{}; state().unitsOf.clear(); state().lastUnits=nullptr; state().lastProgram=0;
    fake::drawFbo=2; fake::readFbo=2; fake::active=0; fake::bound[4]=66; fake::vp[2]=2400;
    fake::depthFunc=0x0203; fake::depthMask=0; fake::scissorOn=1; fake::depthTest=1; fake::polyOff=0;
    useProgramDetour(7); fake::calls.clear(); fake::shadowDraws=0;
    unsigned fr0=state().frame;
    drawElementsDetour(4,6,0x1403,nullptr);   // first caster draw of the frame
    CHECK(fake::shadowDraws==3);                                   // drawn a second time with ShadowPass=1
    CHECK(fake::shadowDrawFbo!=2 && fake::shadowDrawFbo>=10);      // into our own framebuffer
    CHECK(fake::shadowDrawVp==kShadowSize);                        // at shadow resolution
    CHECK(fake::shadowPassVal==0);                                 // ShadowPass back to 0
    CHECK(fake::drawFbo==2 && fake::vp[2]==2400);                  // FBO + viewport restored
    CHECK(fake::depthFunc==0x0203 && fake::depthMask==0 && fake::scissorOn==1 && fake::depthTest==1 && fake::polyOff==0); // state restored
    CHECK(fake::bound[4]==66 && fake::active==0);                  // game's texture restored
    CHECK(fake::scissorAtDraw==1 && fake::cascadeScissors.size()==3);   // every cascade is scissored to its own atlas tile
    CHECK(fake::cascadeScissors[0]==(std::array<int,4>{0,0,kShadowSize,kShadowSize}) && fake::cascadeScissors[1]==(std::array<int,4>{kShadowSize,0,kShadowSize,kShadowSize}) && fake::cascadeScissors[2]==(std::array<int,4>{2*kShadowSize,0,kShadowSize,kShadowSize}));
    CHECK(fake::scBox[2]==2400 && fake::scBox[3]==1200 || fake::scBox[0]==0);   // scissor box restored (game scissor was on)
    CHECK(fake::vp[0]==0 && fake::vp[1]==0 && fake::vp[2]==2400 && fake::vp[3]==1200);   // viewport restored even after the last cascade
    CHECK(fake::calls["Clear"]==1);
    drawElementsDetour(4,6,0x1403,nullptr);   // second draw, same frame: no second clear
    CHECK(fake::calls["Clear"]==1 && fake::shadowDraws==6);
    CHECK(!state().sh.readValid);                                  // first frame: receivers still get the white fallback
    const int w0=state().sh.write; unsigned tex0=state().sh.tex[w0];
    { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } }
    CHECK(state().sh.readValid && state().sh.write==(w0^1) && state().frame==fr0+1);
    drawElementsDetour(4,6,0x1403,nullptr);   // next frame: receivers read last frame's map, casters write the other one
    CHECK(fake::calls["Clear"]==2);
    CHECK(state().sh.tex[state().sh.write]!=tex0);
    CHECK(fake::bound[4]==66);
    // program without ShadowPass is never cast
    useProgramDetour(6); fake::shadowDraws=0; drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::shadowDraws==0);
    // resolution comes from the material's ShadowRes.x and is applied once per frame
    { useProgramDetour(7); fake::settingsX=512.0f; { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } } fake::shadowDraws=0;
      drawElementsDetour(4,6,0x1403,nullptr);
      CHECK(state().sh.size==512 && fake::shadowDrawVp==512 && fake::shadowDraws==3);   // maps recreated at the new size
      CHECK(!state().sh.readValid);                                                       // old-size map is never read
      fake::settingsX=99999.0f; { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } }
      drawElementsDetour(4,6,0x1403,nullptr);
      CHECK(state().sh.size==kShadowSizeMax && fake::shadowDrawVp==kShadowSizeMax);       // clamped
      fake::settingsX=0.0f; { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } }
      drawElementsDetour(4,6,0x1403,nullptr);
      CHECK(state().sh.size==kShadowSize);                                                // unset -> default
      fake::calls.clear(); drawElementsDetour(4,6,0x1403,nullptr);
      CHECK(fake::calls["GetUniformfv"]==0);                                              // only read once per frame
    }
    // game with its own scissor off and a reversed depth range: tile scissor is switched off again, depth range is put back
    { fake::scissorOn=0; fake::depthRange[0]=1.0f; fake::depthRange[1]=0.0f; fake::cascadeScissors.clear(); fake::calls.clear();
      { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } }
      drawElementsDetour(4,6,0x1403,nullptr);
      CHECK(fake::scissorOn==0 && fake::cascadeScissors.size()==3);
      CHECK(fake::depthRange[0]==1.0f && fake::depthRange[1]==0.0f);            // restored
      CHECK(fake::calls["DepthRangef"]==2);                                      // 0..1 for the casts, then back
      fake::depthRange[0]=0.0f; fake::depthRange[1]=1.0f; fake::scissorOn=1; }
    // Minecraft's own program (ShadowPass + s_ShadowMap but no ShadowRes / ShadowCull) is neither replayed nor given our map
    { state().sh=Shadow{}; state().unitsOf.clear(); state().lastUnits=nullptr; state().lastProgram=0; fake::bound[4]=66; fake::shadowDraws=0;
      useProgramDetour(11); { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } }
      drawElementsDetour(4,6,0x1403,nullptr);
      CHECK(fake::shadowDraws==0 && !state().sh.created);                        // no caster redraw, no maps created
      CHECK(fake::bound[4]==66); }
    std::printf("shadow pass checks done\n"); }

  // ---------------- transparent casters (all-casters map + colour) ----------------
  { state().sh=Shadow{}; state().tr=Track{}; state().unitsOf.clear(); state().lastUnits=nullptr; state().lastProgram=0;
    fake::drawFbo=2; fake::readFbo=3; fake::active=0; fake::bound[4]=66; fake::bound[5]=55; fake::bound[6]=44; fake::vp[2]=2400;
    fake::blendOn=1; fake::colorMaskOn=0; fake::calls.clear(); fake::shadowDraws=0; fake::castFbos.clear();
    useProgramDetour(8);
    drawElementsDetour(4,6,0x1403,nullptr);   // first transparent caster of the frame
    State& st=state();
    CHECK(fake::shadowDraws==3 && fake::castFbos.size()==3);                       // one extra draw, no opaque one
    CHECK(fake::castFbos[0]==(int)st.sh.allFbo[st.sh.write]);                      // into the all-casters framebuffer
    CHECK(fake::calls["BlitFramebuffer"]==1);                                      // opaque depth copied into it
    CHECK(fake::calls["Clear"]==2);                                                // opaque depth cleared + colour cleared
    CHECK(fake::shadowPassVal==0);
    CHECK(fake::drawFbo==2 && fake::readFbo==3 && fake::vp[2]==2400);              // draw/read framebuffer + viewport restored
    CHECK(fake::blendOn==1);                                                       // game's blending restored
    drawElementsDetour(4,6,0x1403,nullptr);   // second transparent caster, same frame
    CHECK(fake::calls["BlitFramebuffer"]==1 && fake::calls["Clear"]==2 && fake::shadowDraws==6);   // map started only once
    // an opaque caster after the first transparent one is added to both maps
    fake::shadowDraws=0; fake::castFbos.clear(); useProgramDetour(7); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::shadowDraws==6 && fake::castFbos[0]==(int)st.sh.fbo[st.sh.write] && fake::castFbos[3]==(int)st.sh.allFbo[st.sh.write]);
    CHECK(fake::blendOn==1);
    // next frame: opaque caster first -> only the opaque map until a transparent one shows up
    { { gFrame.fetch_add(1); syncFrame(st); } }
    CHECK(st.sh.readValid && st.sh.allReadValid);
    fake::shadowDraws=0; fake::castFbos.clear(); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::shadowDraws==3 && fake::castFbos[0]==(int)st.sh.fbo[st.sh.write]);
    // receiver program: reads last frame's three maps, game's bindings are restored
    const int rd=st.sh.write^1; (void)rd;
    useProgramDetour(9); fake::calls.clear(); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::bound[4]==66 && fake::bound[5]==55 && fake::bound[6]==44 && fake::active==0);
    // a frame without transparent casters: the all-casters maps must not be handed out (stale data)
    { { gFrame.fetch_add(1); syncFrame(st); } }
    CHECK(st.sh.readValid && !st.sh.allReadValid);
    { fake::calls.clear(); fake::bound[5]=55; useProgramDetour(9);
      int seen=-1; (void)seen;
      activeTextureDetour(0x84C0+5); bindTextureDetour(0x0DE1,55); activeTextureDetour(0x84C0);
      drawElementsDetour(4,6,0x1403,nullptr);
      CHECK(fake::bound[5]==55 && fake::active==0); }   // game's binding restored; unit 5 held the opaque map during the draw
    std::printf("transparent caster checks done\n"); }


  // ---------------- depth format (ShadowRes.y) ----------------
  { state().sh=Shadow{}; state().tr=Track{}; state().unitsOf.clear(); state().lastUnits=nullptr; state().lastProgram=0;
    fake::drawFbo=2; fake::readFbo=2; fake::settingsX=1024.0f;
    useProgramDetour(7);
    fake::settingsY=0.0f; drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(state().sh.format==0x81A5 && fake::lastDepthFormat==0x81A5);            // unset -> default DEPTH_COMPONENT16
    fake::lastDepthFormat=0; { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } } drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::lastDepthFormat==0);                                              // unchanged: no recreation
    fake::settingsY=24.0f; { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } } drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(state().sh.format==0x81A6 && fake::lastDepthFormat==0x81A6 && state().sh.size==1024);   // 24 bit, size kept
    fake::settingsY=32.0f; { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } } drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(state().sh.format==0x8CAC);                                             // 32 bit float
    // transparent caster after a format change: all-casters map uses the same format as the opaque one
    fake::lastDepthFormat=0; useProgramDetour(8); { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } } drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::lastDepthFormat==0x8CAC);
    fake::settingsY=0.0f; fake::settingsX=0.0f;
    std::printf("depth format checks done\n"); }
  // ---------------- cost of one caster draw (GL calls issued on top of the game's own draw) ----------------
  { state().sh=Shadow{}; state().tr=Track{}; state().unitsOf.clear(); state().lastUnits=nullptr; state().lastProgram=0;
    fake::drawFbo=2; fake::readFbo=2; fake::active=0; fake::bound[4]=66;
    // what the game typically has during chunk draws: depth test + writes on, LEQUAL, no scissor, no polygon offset
    fake::scissorOn=0; fake::depthTest=1; fake::depthMask=1; fake::depthFunc=0x0203; fake::polyOff=0; fake::vp[2]=2400;
    auto perDraw=[&](int prog,const char* label){
      useProgramDetour(prog); drawElementsDetour(4,6,0x1403,nullptr);      // warm up (creates the maps)
      State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } drawElementsDetour(4,6,0x1403,nullptr);
      fake::calls.clear(); for(int i=0;i<100;i++) drawElementsDetour(4,6,0x1403,nullptr);
      int tot=0,gets=0; for(auto&kv:fake::calls){ tot+=kv.second; if(kv.first.rfind("Get",0)==0||kv.first=="IsEnabled") gets+=kv.second; }
      std::printf("%-18s %5.1f GL calls per draw (%4.1f of them state queries)\n",label,tot/100.0,gets/100.0); };
    perDraw(7,"opaque caster");
    perDraw(8,"transparent caster");
    perDraw(9,"receiver only"); }
  // ---------------- chunk culling (ShadowCull) ----------------
  { state().sh=Shadow{}; state().tr=Track{}; state().unitsOf.clear(); state().lastUnits=nullptr; state().lastProgram=0;
    fake::drawFbo=2; fake::readFbo=2; fake::active=0; fake::vp[2]=2400; fake::depthFunc=0x0203; fake::depthMask=0; fake::scissorOn=1; fake::depthTest=1; fake::polyOff=0;
    fake::timeOfDay=0.0f; fake::cullZ=1.0f;   // sun straight up: light-space right = z, up = x
    auto setT=[&](float x,float y,float z,bool layoutA){ for(int i=0;i<16;i++) fake::modelM[i]=0.0f; fake::modelM[0]=fake::modelM[5]=fake::modelM[10]=fake::modelM[15]=1.0f;
      if(layoutA){ fake::modelM[12]=x; fake::modelM[13]=y; fake::modelM[14]=z; } else { fake::modelM[3]=x; fake::modelM[7]=y; fake::modelM[11]=z; } };
    useProgramDetour(10);
    auto drawn=[&]{ fake::shadowDraws=0; drawElementsDetour(4,6,0x1403,nullptr); return fake::shadowDraws; };
    setT(0,0,0,true);        CHECK(drawn()==3);   // chunk at the camera is cast
    setT(32,-16,-32,true);   CHECK(drawn()==3);   // inside the 64 block map
    setT(0,0,200,true);      CHECK(drawn()==0);   // far outside in light-space "right"
    setT(-200,0,0,true);     CHECK(drawn()==0);   // far outside in light-space "up"
    setT(0,300,0,true);      CHECK(drawn()==3);   // far above only: stays (height is along the sun, handled by depth clipping)
    setT(0,0,200,false);     CHECK(drawn()==0);   // other matrix layout, same result
    setT(0,0,0,false);       CHECK(drawn()==3);
    fake::modelM[0]=0.0625f; setT(0,0,200,true); fake::modelM[0]=0.0625f; CHECK(drawn()==3);   // scaled matrix: not understood, never culled
    fake::modelM[0]=1.0f; fake::modelM[12]=0; fake::modelM[13]=0; fake::modelM[14]=200; fake::modelM[3]=5.0f; CHECK(drawn()==3);   // both layouts nonzero: never culled
    { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } }
    fake::cullZ=0.0f; setT(0,0,200,true); CHECK(drawn()==3);   // z = 0 turns culling off (new frame re-reads the uniform)
    // an instanced draw is never culled
    fake::cullZ=1.0f; { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } } setT(0,0,200,true);
    fake::shadowDraws=0; fake::calls.clear(); drawElementsInstancedDetour(4,6,0x1403,nullptr,4); CHECK(fake::calls["GetUniformfv"]<=1);
    // per frame: ShadowCull + GameTimeOfDay are read once, only the model matrix once per draw
    { State& st=state(); { gFrame.fetch_add(1); syncFrame(st); } } fake::calls.clear(); setT(0,0,200,true);
    for(int i=0;i<50;i++) drawn();
    std::printf("culled chunk draws: %d GetUniformfv over 50 draws (expect 52)\n",fake::calls["GetUniformfv"]);
    CHECK(fake::calls["GetUniformfv"]==52);
    std::printf("culling checks done\n"); }

  // three passes (opaque / alpha test / transparent) interleave and all sample s_ScreenBuffer: each program keeps its own copy
  { state().tr=Track{}; fake::fboComplete=true; fake::drawFbo=2; fake::readFbo=2; fake::readBuffer=0x8CE0; gGetCurrentSurface=nullptr; fake::active=0;
    fake::progUnit[12][0]=3; fake::progUnit[13][0]=3; fake::progUnit[14][0]=3;
    unsigned f2=2; deleteFramebuffersDetour(1,&f2);
    gFrame.fetch_add(1); syncFrame(state()); fake::calls.clear();
    int seen[3]={0,0,0};
    for(int i=0;i<30;i++){ for(int k=0;k<3;k++){ useProgramDetour(12+k); drawElementsDetour(4,6,0x1403,nullptr); seen[k]=fake::drawSeenUnit3; } }
    const int blits=fake::calls["BlitFramebuffer"];
    std::printf("3 interleaved passes: textures %d %d %d, blits=%d\n",seen[0],seen[1],seen[2],blits);
    CHECK(seen[0]!=seen[1] && seen[1]!=seen[2] && seen[0]!=seen[2]);
    CHECK(seen[0]>=100 && seen[1]>=100 && seen[2]>=100);
    CHECK(blits==3*(int)kMaxCopiesPerFrame);
    { State& st=state(); int si=slotFor(st,kScreen,14); CHECK(st.slot[kScreen][si].copiesThisFrame==kMaxCopiesPerFrame && st.slot[kScreen][si].own.valid); }
    gFrame.fetch_add(1); syncFrame(state()); fake::calls.clear();
    useProgramDetour(14); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::calls["BlitFramebuffer"]==1 && fake::drawSeenUnit3==seen[2]);   // new frame: the transparent pass copies again, into its own texture
    CHECK(fake::bound[3]==77 && fake::active==0);
  }

  // previous frame's depth + PrevViewProj
  { state().tr=Track{}; fake::fboComplete=true; fake::drawFbo=2; fake::readFbo=2; fake::readBuffer=0x8CE0; gGetCurrentSurface=nullptr; fake::active=0;
    fake::bound[7]=66;
    for(int i=0;i<16;i++){ fake::vpM[i]=0.0f; fake::lastVP[i]=-1.0f; }
    auto frameEnd2=[&]{ gFrame.fetch_add(1); syncFrame(state()); };
    frameEnd2();
    fake::vpM[0]=1.0f; useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::drawSeenUnit7!=66 && fake::drawSeenUnit7>=100 && fake::bound[7]==66);   // no previous depth yet: 1x1 fallback, game binding restored
    CHECK(fake::lastVP[0]==1.0f);                                          // first frame: PrevViewProj = current matrix
    frameEnd2(); fake::vpM[0]=2.0f;
    state().slot[kDepth][0].own.tex=555; state().slot[kDepth][0].own.valid=true; state().prevSlot[kDepth]=0;   // the fake GL cannot copy depth: pretend a transparent pass did last frame
    fake::calls.clear(); fake::vpUploads=0;
    useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::lastVP[0]==1.0f && fake::vpUploads==1);                    // PrevViewProj = last frame's u_viewProj
    CHECK(fake::drawSeenUnit7==555 && fake::bound[7]==66);                 // last frame's depth copy bound to the prev depth sampler, game binding restored
    drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::calls["GetUniformfv"]==1 && fake::vpUploads==2);           // the camera matrix is read once per frame, the uniform is set per draw
    frameEnd2(); useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::lastVP[0]==2.0f);
    // a program without u_viewProj but with u_proj and u_view: PrevViewProj = proj * view
    for(int i=0;i<16;i++) fake::lastVP[i]=-1.0f;
    frameEnd2(); useProgramDetour(18); drawElementsDetour(4,6,0x1403,nullptr);
    frameEnd2(); useProgramDetour(18); drawElementsDetour(4,6,0x1403,nullptr);   // second frame: prev = last frame's proj * view
    CHECK(fake::lastVP[0]==2.0f && fake::lastVP[5]==3.0f && fake::lastVP[12]==10.0f && fake::lastVP[10]==1.0f);
    // no capture for a few frames (another world without transparent geometry): the prev buffers must not serve the old picture
    { State& st=state(); st.prevSlot[kScreen]=0; st.prevSlot[kDepth]=0; st.noAny[kScreen]=st.noAny[kDepth]=0; st.lastCaptureSlot[kScreen]=st.lastCaptureSlot[kDepth]=-1;
      for(unsigned i=0;i<kPrevStaleFrames-1;i++){ frameEnd2(); }
      CHECK(st.prevSlot[kScreen]==0 && st.prevSlot[kDepth]==0);   // still fresh enough
      frameEnd2();
      CHECK(st.prevSlot[kScreen]==-1 && st.prevSlot[kDepth]==-1);
      st.lastCaptureSlot[kScreen]=0; st.regular[kScreen]=true; frameEnd2();
      CHECK(st.prevSlot[kScreen]==0 && st.noAny[kScreen]==0 && st.noCapture[kScreen]==0); }
    std::printf("prev depth / PrevViewProj checks done\n"); }

  // late capture: no shader pass takes the copy, the mod takes it before the first draw of a program that does not use our buffers
  { state().tr=Track{}; fake::fboComplete=true; fake::drawFbo=0; fake::readFbo=0; fake::readBuffer=0x0405; gGetCurrentSurface=nullptr; fake::active=0;
    State& st=state();
    auto nextFrame2=[&]{ gFrame.fetch_add(1); syncFrame(state()); };
    nextFrame2(); nextFrame2();
    for(int i=0;i<3;i++){ useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr); }   // world draws: prev-depth receiver
    nextFrame2();
    for(int i=0;i<3;i++){ useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr); }
    nextFrame2();
    // steady state: 3 world draws per frame, no shader pass captures
    fake::calls.clear();
    useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr); useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr);
    useProgramDetour(19); drawElementsDetour(4,6,0x1403,nullptr);          // non-world draw too early (2 of 3 world draws): nothing yet
    CHECK(fake::calls["BlitFramebuffer"]==0 && st.lastCaptureSlot[kDepth]<0);
    useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr);          // third world draw
    useProgramDetour(19); drawElementsDetour(4,6,0x1403,nullptr);          // first non-world draw after the last world draw: late capture
    CHECK(st.lateCaptures>=1 && st.lastCaptureSlot[kScreen]<0 && st.lateDone);   // prev screen is not read by program 15, only prev depth
    const int blitsAfter=fake::calls["BlitFramebuffer"];
    useProgramDetour(19); drawElementsDetour(4,6,0x1403,nullptr);          // only once per frame
    CHECK(fake::calls["BlitFramebuffer"]==blitsAfter);
    // a depth clear in the middle of the frame (before the hand): the capture happens right before it, and not again after the last world draw
    nextFrame2(); fake::calls.clear(); const unsigned lcBefore=st.lateCaptures;
    clearDetour(0x100);                                                     // frame start clear: no world draw yet, nothing happens
    CHECK(st.lateCaptures==lcBefore);
    for(int i=0;i<3;i++){ useProgramDetour(15); drawElementsDetour(4,6,0x1403,nullptr); }
    clearDetour(0x100);                                                     // mid-frame depth clear
    CHECK(st.lateCaptures==lcBefore+1 && st.lateDone);
    useProgramDetour(19); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(st.lateCaptures==lcBefore+1);
    std::printf("late capture checks done (lateCaptures=%u)\n",st.lateCaptures);
  }

  // DataPass: the program is redrawn into the mod's own half resolution target, s_PrevDataBuffer shows the finished previous frame
  { state().tr=Track{}; fake::fboComplete=true; fake::drawFbo=0; fake::readFbo=0; fake::active=0; gGetCurrentSurface=nullptr;
    State& st=state(); fake::bound[9]=33; fake::blendOn=1; fake::dataPassVal=0;
    auto nextFrame3=[&]{ gFrame.fetch_add(1); syncFrame(state()); };
    fake::vp[0]=0; fake::vp[1]=0; fake::vp[2]=2400; fake::vp[3]=1200;
    nextFrame3(); fake::dataDraws=0; fake::dataClears=0; fake::calls.clear();
    useProgramDetour(20); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::dataDraws==1 && fake::dataDrawFbo>=10 && fake::dataDrawVp==1200 && fake::dataDrawBlend==0);   // own fbo, half viewport, blending off
    CHECK(fake::drawFbo==0 && fake::vp[2]==2400 && fake::blendOn==1 && fake::dataPassVal==0);                  // everything put back
    CHECK(fake::dataSamplerSeen>=100 && fake::dataSamplerSeen!=33 && fake::bound[9]==33);                      // first frame: black fallback, game binding restored
    CHECK(st.data.created && !st.data.failed && st.data.w==1200 && st.data.h==600);
    const int blackTex=fake::dataSamplerSeen;
    drawElementsDetour(4,6,0x1403,nullptr); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::dataDraws==3 && fake::dataClears==1);                                                           // every draw redrawn, cleared once per frame
    const int writeTex=(int)st.data.tex[st.data.write];
    nextFrame3(); CHECK(st.data.readValid && (int)st.data.tex[st.data.write^1]==writeTex);
    fake::dataClears=0; useProgramDetour(21); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::dataSamplerSeen==writeTex && fake::dataSamplerSeen!=blackTex && fake::bound[9]==33);          // reader: last frame's finished target
    CHECK(fake::dataDraws==3);                                                                                  // a reader alone is not redrawn
    useProgramDetour(20); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::dataClears==1 && (int)st.data.tex[st.data.write]!=writeTex);                                    // cleared again, writes the other texture
    // nothing redrawn for a few frames: the old picture is not shown any more
    for(unsigned i=0;i<kPrevStaleFrames+1;i++) nextFrame3();
    CHECK(!st.data.readValid);
    // draws into an offscreen framebuffer are not redrawn
    fake::drawFbo=2; fake::dataDraws=0; useProgramDetour(20); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::dataDraws==0);
    fake::drawFbo=0;
    // tiny viewport (shadow cascade, icons): not redrawn
    fake::vp[2]=32; fake::vp[3]=32; useProgramDetour(20); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::dataDraws==0);
    fake::vp[2]=2400; fake::vp[3]=1200;
    // an incomplete framebuffer turns the feature off for good, the draw itself still happens
    state().data=DataTarget{}; fake::fboComplete=false; nextFrame3(); fake::dataDraws=0;
    useProgramDetour(20); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(st.data.failed && fake::dataDraws==0 && fake::drawFbo==0);
    fake::fboComplete=true; useProgramDetour(20); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::dataDraws==0);
    state().data=DataTarget{};
    std::printf("data pass checks done\n"); }

  // point lights: scan -> PBO -> detected light -> uniforms and per face shadow replays
  { state().tr=Track{}; fake::fboComplete=true; fake::drawFbo=0; fake::readFbo=0; fake::active=0; gGetCurrentSurface=nullptr;
    State& st=state(); fake::bound[11]=44; fake::dataPassVal=0; fake::ptPassX=0; fake::timeOfDay=0.5f;   // midnight
    fake::vp[0]=0; fake::vp[1]=0; fake::vp[2]=2400; fake::vp[3]=1200;
    auto nextFrame4=[&]{ gFrame.fetch_add(1); syncFrame(state()); };
    for(int i=0;i<kScanInterval*2 && (state().frame%kScanInterval)!=0;i++) nextFrame4();
    fake::scanBuf.assign(600*300*4,0);
    for(int y=150;y<154;y++) for(int x=300;x<304;x++){ unsigned char* q=&fake::scanBuf[((size_t)y*600+x)*4]; q[0]=0x0A; q[1]=0; q[2]=0; q[3]=255; }
    fake::readPixelsCalls=0; fake::scanDraws=0; fake::mapCalls=0;
    useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::scanDraws==1 && st.pl.scanDrawn && st.pl.scanW==600 && st.pl.scanH==300);                       // quarter resolution scan, once per interval
    drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::scanDraws==2);                                          // same frame: every draw of the program is redrawn
    nextFrame4(); CHECK(fake::readPixelsCalls==1 && st.pl.pending);
    nextFrame4(); CHECK(fake::mapCalls==0);
    nextFrame4(); CHECK(fake::mapCalls==1 && !st.pl.pending);                                                   // processed two frames after the scan
    CHECK(st.pl.l[0].used && std::fabs(st.pl.l[0].abs[0]-100.5f)<0.01f && std::fabs(st.pl.l[0].abs[1]-64.5f)<0.01f && std::fabs(st.pl.l[0].abs[2]-190.5f)<0.01f);
    // a second detection of the same light from a slightly different view does not move it
    { const float before=st.pl.l[0].abs[0]; fake::scanBuf.assign(600*300*4,0); for(int y=150;y<154;y++) for(int x2=304;x2<308;x2++){ unsigned char* q=&fake::scanBuf[((size_t)y*600+x2)*4]; q[0]=0x0A; q[3]=255; }
      for(int i=0;i<kScanInterval*2 && (state().frame%kScanInterval)!=0;i++) nextFrame4(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr); nextFrame4(); nextFrame4(); nextFrame4();
      CHECK(st.pl.l[0].abs[0]==before && st.pl.l[1].used==false); }
    // uniforms: position relative to the camera + radius, unused lights zero
    fake::calls.clear(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(std::fabs(fake::lightU[0][0]-0.5f)<0.01f && std::fabs(fake::lightU[0][2]+9.5f)<0.01f && fake::lightU[0][3]==kLightRadius && fake::lightU[1][3]==0.0f);
    CHECK(fake::bound[11]==44);                                                                                  // game's texture unit restored
    // the game re-uploads the declared default (zero) between draws of the same frame: the next draw puts the light back
    fake::lightU[0][3]=0.0f; drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::lightU[0][3]==kLightRadius);
    // shadow faces: chunk centred on the light is drawn into all 6 faces, far chunk into none
    for(int i=0;i<16;i++) fake::modelM[i]=0; fake::modelM[0]=fake::modelM[5]=fake::modelM[10]=fake::modelM[15]=1; fake::modelM[12]=-8; fake::modelM[13]=-8; fake::modelM[14]=-18;
    nextFrame4(); fake::ptDraws=0; fake::ptVpN=0; fake::ptPassX=0;
    useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::ptDraws==6 && fake::ptPassX==0 && fake::drawFbo==0 && fake::vp[2]==2400 && st.pl.created && !st.pl.failed);
    CHECK(fake::cullAtPtDraw==0 && fake::cullOn==1);                                                            // no face culling in the light's passes, the game's state is back afterwards
    CHECK(fake::ptVp[0][0]==0 && fake::ptVp[1][0]==kPointRes && fake::ptVp[2][0]==2*kPointRes && fake::ptVp[3][1]==kPointRes);   // 3 x 2 tiles per light
    fake::ptDraws=0; fake::modelM[12]=500; fake::modelM[13]=0; fake::modelM[14]=500; nextFrame4(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(fake::ptDraws==0);
    // day / night: no point light shadows while the sun is up, they are back at dusk
    fake::modelM[12]=-8; fake::modelM[13]=-8; fake::modelM[14]=-18;
    fake::timeOfDay=0.01f; fake::ptDraws=0; nextFrame4(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::ptDraws==0);   // noon
    fake::timeOfDay=0.2f; fake::ptDraws=0; nextFrame4(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::ptDraws==0);   // sun still high
    fake::timeOfDay=0.24f; fake::ptDraws=0; nextFrame4(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::ptDraws==6);  // sun at the horizon
    fake::timeOfDay=0.5f; fake::ptDraws=0; nextFrame4(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::ptDraws==6);   // midnight
    fake::timeOfDay=0.01f; fake::ptDraws=0; nextFrame4(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::ptDraws==0);
    fake::timeOfDay=0.0f; fake::ptDraws=0; nextFrame4(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr); CHECK(fake::ptDraws==6);   // time uniform never uploaded (all zero): unknown, not gated
    for(unsigned i=0;i<kPrevStaleFrames+1;i++) nextFrame4();
    CHECK(!st.pl.readValid);                                                                                      // the atlas is dropped while it is not written
    fake::timeOfDay=0.5f;
    // lights are remembered while they are off screen or simply not scanned
    for(unsigned i=0;i<3000;i++) nextFrame4();
    fake::calls.clear(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(st.pl.count==1 && fake::lightU[0][3]==kLightRadius);
    // a scan that covers the light's place without finding it three times in a row removes it
    auto scanOnce=[&](bool withLight){
      for(int i=0;i<kScanInterval*2 && (state().frame%kScanInterval)!=0;i++) nextFrame4();
      fake::scanBuf.assign(600*300*4,0);
      if(withLight) for(int y=150;y<154;y++) for(int x=300;x<304;x++){ unsigned char* q=&fake::scanBuf[((size_t)y*600+x)*4]; q[0]=0x0A; q[3]=255; }
      useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr); nextFrame4(); nextFrame4(); nextFrame4(); };
    fake::timeOfDay=0.5f;
    scanOnce(false); scanOnce(false); CHECK(st.pl.l[0].used);                                                     // two misses: still there
    scanOnce(true); scanOnce(false); scanOnce(false); CHECK(st.pl.l[0].used);                                     // a hit resets the counter
    scanOnce(false); CHECK(!st.pl.l[0].used);                                                                      // third miss in a row
    fake::calls.clear(); useProgramDetour(22); drawElementsDetour(4,6,0x1403,nullptr);
    CHECK(st.pl.count==0 && fake::lightU[0][3]==0.0f);
    state().pl=PointLights{}; fake::timeOfDay=0.0f;
    std::printf("point light checks done\n"); }

  // frame counter is global: a swap on another thread must advance this thread's frame
  { const unsigned before=state().frame; std::thread t([]{ gFrame.fetch_add(1); gFrame.fetch_add(1); }); t.join();
    fake::curProgram=0; drawElementsDetour(4,6,0x1403,nullptr); CHECK(state().frame==before+2 && state().frame==gFrame.load()); }
  std::printf("%s (%d failures)\n",fails?"FAILED":"all checks passed",fails);
  return fails?1:0;
}
