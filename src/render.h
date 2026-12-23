
#define NOMINMAX
#define UNICODE
#define _UNICODE
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <commdlg.h>
#include <mmsystem.h>
#include <psapi.h>
#include <wincodec.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <chrono>
#include <map>
#include <algorithm>
#include <memory>
#include "json.hpp"
#define CGLTF_IMPLEMENTATION
#include "cgltf.h"
#include "SpoutDX.h"
#include "audio.h"
using namespace DirectX;
using namespace std;
using Microsoft::WRL::ComPtr;
using J=nlohmann::json;
using Mat=XMMATRIX;
using Tex=ComPtr<ID3D11ShaderResourceView>;
using Buf=ComPtr<ID3D11Buffer>;
void check(HRESULT h){if(FAILED(h))throw runtime_error("DirectX / WIC "+to_string(unsigned(h)));}
const char *shader=R"(
cbuffer Data {row_major float4x4 vp; float4 color; float4 opt; float4 shade; float4 light; float4 lighting; row_major float4x4 bones[512];};
struct V {float4 pos:SV_Position;float2 uv:TEXCOORD;float3 normal:NORMAL;};
V vs(float3 p:POSITION,float2 uv:TEXCOORD,uint4 j:BLENDINDICES,float4 w:BLENDWEIGHT,float3 n:NORMAL){
 V o; o.uv=uv; float4 a=float4(p,1);
 float4 b=mul(a,bones[j.x])*w.x+mul(a,bones[j.y])*w.y+mul(a,bones[j.z])*w.z+mul(a,bones[j.w])*w.w;
 
 float4 dir=float4(n,0);
 o.normal=(mul(dir,bones[j.x])*w.x+mul(dir,bones[j.y])*w.y+mul(dir,bones[j.z])*w.z+mul(dir,bones[j.w])*w.w).xyz;
 if(lighting.z>0)b.xyz+=o.normal*rsqrt(max(dot(o.normal,o.normal),.000001))*lighting.z;
 o.pos=mul(b,vp); return o;
}
Texture2D img:register(t0);Texture2D shadeImg:register(t1); SamplerState sm;
float4 ps(V i):SV_Target{
 if(opt.w>0){float2 diff=i.pos.xy-opt.yz;clip(opt.w*opt.w-dot(diff,diff));}
 float4 c=img.Sample(sm,i.uv)*color;
 if(lighting.z>0){
  if(opt.x>=0){clip(c.a-opt.x);c.a=1;}
  return float4(shade.rgb,c.a);
 }

 if(dot(i.normal,i.normal)>.0001){
  float incidence=dot(normalize(i.normal),light.xyz);
  if(shade.w>=0){
  float d=incidence+light.w;
  float lit=saturate(.5+.5*d/max(.001,1-shade.w));
  float3 dark=shadeImg.SampleLevel(sm,i.uv,0).rgb*shade.rgb;
  
   c.rgb=lerp(dark,c.rgb,lit);
  }
  float diffuse=saturate(.35+.65*incidence);
  c.rgb*=1+lighting.y*(diffuse-.78);
 
 }
 if(opt.x>=0){clip(c.a-opt.x);c.a=1;}
 c.rgb=saturate(c.rgb*lighting.x);
 return c;
}
V full(uint id:SV_VertexID){V o;o.normal=0;o.uv=float2((id<<1)&2,id&2);o.pos=float4(o.uv*float2(2,-2)+float2(-1,1),0,1);return o;}

float4 disk(V i):SV_Target{
 float2 d=i.pos.xy-opt.yz;float dist2=dot(d,d);
 clip(opt.w*opt.w-dist2);clip(dist2-opt.x*opt.x);
 return color;
}
float4 preview(V i):SV_Target{
 float4 c=img.Sample(sm,i.uv);
 float g=.15+.035*fmod(floor(i.pos.x/18)+floor(i.pos.y/18),2);
 return float4(c.rgb+(1-c.a)*float3(g,g+.035,g+.065),1);
}
)";
struct Vertex{XMFLOAT3 p;XMFLOAT2 uv;UINT j[4]{};float w[4]{1};XMFLOAT3 normal{};};
struct Constants{Mat vp;XMFLOAT4 color,opt,shade,light,lighting{1,0,0,0};Mat bones[512];};
struct Renderer{
 ComPtr<ID3D11Device>d;ComPtr<ID3D11DeviceContext>c;ComPtr<IDXGISwapChain>swap;
 ComPtr<ID3D11RenderTargetView>back,target;
 ComPtr<ID3D11Texture2D>out;
 ComPtr<ID3D11DepthStencilView>depth;
 ComPtr<ID3D11VertexShader>vs,full;ComPtr<ID3D11PixelShader>ps,preview,diskPS;
 ComPtr<ID3D11InputLayout>layout;ComPtr<ID3D11SamplerState>sam;
 ComPtr<ID3D11RasterizerState>rs,inkRS;ComPtr<ID3D11BlendState>blend;
 ComPtr<ID3D11DepthStencilState>noWrite;
 ComPtr<IWICImagingFactory>wic;
 Tex view,white; Buf cb; Constants k{};
 spoutDX sender;bool opened=false,sending=false;
 int W,H,pw,ph;bool circle=false,outline=true;XMFLOAT3 sunDir{-.42f,.68f,.83f};
 Buf buffer(UINT n,UINT bind,void* data,bool dyn=false){
  D3D11_BUFFER_DESC b={n,dyn?D3D11_USAGE_DYNAMIC:D3D11_USAGE_DEFAULT,bind,dyn?UINT(D3D11_CPU_ACCESS_WRITE):0};
  D3D11_SUBRESOURCE_DATA init={data};Buf ret;check(d->CreateBuffer(&b,data?&init:nullptr,&ret));return ret;
 }
 Tex texture(UINT w,UINT h,void* p){
  D3D11_TEXTURE2D_DESC b={w,h,1,1,DXGI_FORMAT_R8G8B8A8_UNORM,{1,0},D3D11_USAGE_IMMUTABLE,D3D11_BIND_SHADER_RESOURCE};
  D3D11_SUBRESOURCE_DATA a={p,w*4};ComPtr<ID3D11Texture2D>t;check(d->CreateTexture2D(&b,&a,&t));Tex v;check(d->CreateShaderResourceView(t.Get(),nullptr,&v));return v;
 }
 Tex decode(cgltf_buffer_view* v){
  if(!v)return white;
  ComPtr<IWICStream>s;check(wic->CreateStream(&s));check(s->InitializeFromMemory((BYTE*)cgltf_buffer_view_data(v),DWORD(v->size)));
  ComPtr<IWICBitmapDecoder>dec;check(wic->CreateDecoderFromStream(s.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&dec));
  ComPtr<IWICBitmapFrameDecode>frame;check(dec->GetFrame(0,&frame));UINT w,h;check(frame->GetSize(&w,&h));
  if(!w||!h||w>16384||h>16384)throw runtime_error("texture size");
  ComPtr<IWICBitmapSource>src;check(frame.As(&src));
  if(max(w,h)>2048){float scale=2048.f/max(w,h);w=max(1u,UINT(w*scale));h=max(1u,UINT(h*scale));
   ComPtr<IWICBitmapScaler>sc;check(wic->CreateBitmapScaler(&sc));check(sc->Initialize(src.Get(),w,h,WICBitmapInterpolationModeLinear));check(sc.As(&src));}
  ComPtr<IWICFormatConverter>f;check(wic->CreateFormatConverter(&f));check(f->Initialize(src.Get(),GUID_WICPixelFormat32bppRGBA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
  vector<BYTE>pixels(w*h*4);check(f->CopyPixels(nullptr,w*4,UINT(pixels.size()),pixels.data()));return texture(w,h,pixels.data());
 }
 void init(HWND wnd,int x,int y){
  pw=x;ph=y;DXGI_SWAP_CHAIN_DESC a={};a.BufferDesc={UINT(x),UINT(y),{},DXGI_FORMAT_B8G8R8A8_UNORM};a.SampleDesc.Count=1;a.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;a.BufferCount=2;a.OutputWindow=wnd;a.Windowed=TRUE;
  check(D3D11CreateDeviceAndSwapChain(nullptr,D3D_DRIVER_TYPE_HARDWARE,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&a,&swap,&d,nullptr,&c));
  ComPtr<ID3D11Texture2D>t;check(swap->GetBuffer(0,IID_PPV_ARGS(&t)));check(d->CreateRenderTargetView(t.Get(),nullptr,&back));
  check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&wic)));
  auto compile=[](const char* name,const char* type){ComPtr<ID3DBlob>b,e;auto hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,name,type,0,0,&b,&e);if(FAILED(hr)&&e)throw runtime_error((char*)e->GetBufferPointer());check(hr);return b;};
  auto b=compile("vs","vs_5_0");check(d->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&vs));
  D3D11_INPUT_ELEMENT_DESC el[]={{"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,0},{"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,12},{"BLENDINDICES",0,DXGI_FORMAT_R32G32B32A32_UINT,0,20},{"BLENDWEIGHT",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,36},{"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,52}};
  check(d->CreateInputLayout(el,5,b->GetBufferPointer(),b->GetBufferSize(),&layout));
  b=compile("full","vs_5_0");check(d->CreateVertexShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&full));
  b=compile("ps","ps_5_0");check(d->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&ps));
  b=compile("disk","ps_5_0");check(d->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&diskPS));
  b=compile("preview","ps_5_0");check(d->CreatePixelShader(b->GetBufferPointer(),b->GetBufferSize(),nullptr,&preview));
  D3D11_SAMPLER_DESC s={D3D11_FILTER_MIN_MAG_MIP_LINEAR,D3D11_TEXTURE_ADDRESS_WRAP,D3D11_TEXTURE_ADDRESS_WRAP,D3D11_TEXTURE_ADDRESS_WRAP};s.MaxLOD=FLT_MAX;s.ComparisonFunc=D3D11_COMPARISON_ALWAYS;check(d->CreateSamplerState(&s,&sam));
  D3D11_RASTERIZER_DESC r={D3D11_FILL_SOLID,D3D11_CULL_NONE};r.DepthClipEnable=true;check(d->CreateRasterizerState(&r,&rs));
  r.CullMode=D3D11_CULL_FRONT;r.FrontCounterClockwise=TRUE;r.DepthBias=2;check(d->CreateRasterizerState(&r,&inkRS));
  D3D11_BLEND_DESC bl={};bl.RenderTarget[0]={TRUE,D3D11_BLEND_SRC_ALPHA,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,D3D11_BLEND_ONE,D3D11_BLEND_INV_SRC_ALPHA,D3D11_BLEND_OP_ADD,15};check(d->CreateBlendState(&bl,&blend));
  D3D11_DEPTH_STENCIL_DESC ds={TRUE,D3D11_DEPTH_WRITE_MASK_ZERO,D3D11_COMPARISON_LESS_EQUAL};check(d->CreateDepthStencilState(&ds,&noWrite));
  cb=buffer(sizeof k,D3D11_BIND_CONSTANT_BUFFER,nullptr,true);UINT px=~0u;white=texture(1,1,&px);
  opened=sender.OpenDirectX11(d.Get());sender.SetSenderName("MadoLip");
 }
 void size(int w,int h){
  c->ClearState();view.Reset();target.Reset();depth.Reset();out.Reset();
  W=w;H=h;D3D11_TEXTURE2D_DESC a={UINT(w),UINT(h),1,1,DXGI_FORMAT_B8G8R8A8_UNORM,{1,0},D3D11_USAGE_DEFAULT,D3D11_BIND_RENDER_TARGET|D3D11_BIND_SHADER_RESOURCE};
  check(d->CreateTexture2D(&a,nullptr,&out));check(d->CreateRenderTargetView(out.Get(),nullptr,&target));check(d->CreateShaderResourceView(out.Get(),nullptr,&view));
  a.Format=DXGI_FORMAT_D24_UNORM_S8_UINT;a.BindFlags=D3D11_BIND_DEPTH_STENCIL;ComPtr<ID3D11Texture2D>t;check(d->CreateTexture2D(&a,nullptr,&t));check(d->CreateDepthStencilView(t.Get(),nullptr,&depth));
 }
 bool fillCircle=false,ring=false;
 COLORREF fillRGB=RGB(228,218,255),ringRGB=RGB(255,255,255);
 int ringSize=6;
 void circleLayer(bool rim){
  float radius=min(W,H)*.5f;
  auto rgb=rim?ringRGB:fillRGB;
  auto oldColor=k.color,oldOpt=k.opt;
  k.color={GetRValue(rgb)/255.f,GetGValue(rgb)/255.f,GetBValue(rgb)/255.f,1};
  k.opt={rim?radius-ringSize:0.f,W*.5f,H*.5f,radius};
  update(cb.Get(),&k,96);
  k.color=oldColor;k.opt=oldOpt;
  c->OMSetRenderTargets(1,target.GetAddressOf(),nullptr);c->OMSetBlendState(nullptr,nullptr,~0u);
  c->IASetInputLayout(nullptr);c->VSSetShader(full.Get(),nullptr,0);c->PSSetShader(diskPS.Get(),nullptr,0);
  c->PSSetConstantBuffers(0,1,cb.GetAddressOf());c->Draw(3,0);
  c->OMSetRenderTargets(1,target.GetAddressOf(),depth.Get());
  c->IASetInputLayout(layout.Get());c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);
 }
 void begin(){
  float zero[4]{};c->ClearRenderTargetView(target.Get(),zero);c->ClearDepthStencilView(depth.Get(),D3D11_CLEAR_DEPTH,1,0);
  c->OMSetRenderTargets(1,target.GetAddressOf(),depth.Get());D3D11_VIEWPORT v={0,0,float(W),float(H),0,1};c->RSSetViewports(1,&v);c->RSSetState(rs.Get());
  c->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);c->IASetInputLayout(layout.Get());c->VSSetShader(vs.Get(),nullptr,0);c->PSSetShader(ps.Get(),nullptr,0);c->PSSetSamplers(0,1,sam.GetAddressOf());c->VSSetConstantBuffers(0,1,cb.GetAddressOf());c->PSSetConstantBuffers(0,1,cb.GetAddressOf());
  if(circle&&fillCircle)circleLayer(false);
 }
 void update(ID3D11Buffer*b,void*ptr,size_t n){D3D11_MAPPED_SUBRESOURCE m;check(c->Map(b,0,D3D11_MAP_WRITE_DISCARD,0,&m));memcpy(m.pData,ptr,n);c->Unmap(b,0);}
 void finish(bool send,bool show){
  if(circle&&ring)circleLayer(true);
  c->OMSetRenderTargets(0,nullptr,nullptr);
  if(send)sending=opened&&sender.SendTexture(out.Get());else if(sending){sender.ReleaseSender();sending=false;sender.SetSenderName("MadoLip");}
  if(show){
   c->OMSetRenderTargets(1,back.GetAddressOf(),nullptr);c->OMSetBlendState(nullptr,nullptr,~0u);
   float scale=min(float(pw)/W,float(ph)/H);D3D11_VIEWPORT v={(pw-W*scale)/2,(ph-H*scale)/2,W*scale,H*scale,0,1};c->RSSetViewports(1,&v);
   float bg[]={.08f,.1f,.14f,1};c->ClearRenderTargetView(back.Get(),bg);
   c->IASetInputLayout(nullptr);c->VSSetShader(full.Get(),nullptr,0);c->PSSetShader(preview.Get(),nullptr,0);c->PSSetShaderResources(0,1,view.GetAddressOf());c->Draw(3,0);check(swap->Present(0,0));
   ID3D11ShaderResourceView*nil=nullptr;c->PSSetShaderResources(0,1,&nil);
  }
 }
 ~Renderer(){sender.ReleaseSender();sender.CloseDirectX11();}
};






