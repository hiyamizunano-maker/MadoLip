
#include "render.h"
#include "model.h"
double now(){return chrono::duration<double>(chrono::steady_clock::now().time_since_epoch()).count();}
int test(HWND window){
 ofstream log("test.log");try{
 Renderer r;r.init(window,640,360);r.size(1280,720);
 log<<"device "<<r.opened<<endl;
 r.sender.SetSenderName("MadoLip_Test");
 spoutDX rx;rx.OpenDirectX11(r.d.Get());rx.SetReceiverName("MadoLip_Test");
 Model model;
 for(int i=0;i<10;i++){
  model=Model{};double t=now();model.load(r,i%2?L"one.glb":L"zero.glb");
  int idx=model.basic[4];
  if(idx<0||model.faces.at(idx).name!=(model.old?"Surprised":"surprised"))throw runtime_error("surprise mapping");
  log<<"surprise="<<model.faces[idx].name<<" ";
  log<<"old="<<model.old<<" faces="<<model.faces.size()<<" ms="<<(now()-t)*1000<<endl;
 }
 Voice voice;short data[160]{};for(int i=0;i<160;i++)data[i]=short(5000*sin(i*.314159)+2500*sin(i*.51));
 for(int i=0;i<10;i++)voice.feed(data,50);
 log<<"voice";for(float v:voice.mouth)log<<" "<<v;log<<endl;
 memset(data,0,sizeof data);for(int i=0;i<25;i++)voice.feed(data,50);
 log<<"quiet";for(float v:voice.mouth)log<<" "<<v;log<<endl;
 auto cpu=[](){FILETIME a,b,k,u;GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u);return (double(k.dwLowDateTime)+u.dwLowDateTime)*1e-7;};
 double start=now(),base=cpu();int ok=0;
 for(int i=0;i<300;i++){
  r.begin();model.draw(r,Pose{},float(now()-start),1,0,-1,voice.mouth);r.finish(true,false);
  if(rx.ReceiveTexture())ok++;
  if(i==15){
   log<<"send "<<r.sending<<" receive "<<rx.GetSenderWidth()<<"x"<<rx.GetSenderHeight()<<endl;
   auto t=rx.GetSenderTexture();if(t){
    D3D11_TEXTURE2D_DESC desc;t->GetDesc(&desc);desc.BindFlags=desc.MiscFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D>st;check(r.d->CreateTexture2D(&desc,nullptr,&st));r.c->CopyResource(st.Get(),t);
    D3D11_MAPPED_SUBRESOURCE m;check(r.c->Map(st.Get(),0,D3D11_MAP_READ,0,&m));
    log<<"alpha corner="<<int(((BYTE*)m.pData)[3])<<" center="<<int(((BYTE*)m.pData)[m.RowPitch*(desc.Height/2)+4*(desc.Width/2)+3])<<endl;
    r.c->Unmap(st.Get(),0);
   }
  }
  double wait=start+(i+1)/30.-now();if(wait>0)Sleep(DWORD(wait*1000));
 }
 double dt=now()-start;
 PROCESS_MEMORY_COUNTERS_EX mem{};GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&mem,sizeof mem);
 log<<"time "<<dt<<" fps "<<300/dt<<" cpu% "<<100*(cpu()-base)/dt/GetActiveProcessorCount(ALL_PROCESSOR_GROUPS)<<" WS MiB "<<mem.WorkingSetSize/1048576.<<" rx "<<ok<<endl;
 rx.ReleaseReceiver();rx.CloseDirectX11();return 0;
 }catch(exception&e){log<<e.what()<<endl;return 1;}
}

Renderer gpu;Mic mic;unique_ptr<Model> model;
HWND win,canvas,controls[270]{};
HFONT font,titleFont;
J cfg=J::object();
filesystem::path config;
Pose pose;int chosen=-1,active=-1;
string pathKey;
wstring wide(string s){return filesystem::u8path(s).wstring();}
wstring label(int i){return wide(model->faces.at(i).name);}
bool ticked(int id){return Button_GetCheck(controls[id])==BST_CHECKED;}
int selected(int id){return ComboBox_GetCurSel(controls[id]);}
int value(int id){return int(SendMessage(controls[id],TBM_GETPOS,0,0));}
void status(wstring s){SetWindowText(controls[80],s.c_str());}
void save(){
 try{
  auto tmp=config;tmp+=L".tmp";
  ofstream f(tmp,ios::binary);f<<cfg.dump(1);f.close();
  if(!f||!MoveFileEx(tmp.c_str(),config.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))status(L"設定を保存できません。フォルダーの書き込み権限を確認してください。");
 }catch(...){status(L"設定の保存に失敗しました");}
}
void remember(){
 if(!model)return;
 cfg["models"][pathKey][gpu.circle?"circlePose":"pose"]={pose.x,pose.y,pose.yaw,pose.pitch,pose.zoom};save();
}
HWND keyWindow=nullptr;
const int defaultKeys[]={'1','2','3','4','5','0',VK_F1,VK_F2,VK_F3,VK_F4,VK_F5,VK_F6};
int faceKeys[12]{},keyboardSlot=-1;
bool useKeys=true,otherApps=false;
wstring keyText(int key){
 if(!key)return L"なし";
 if(key>=VK_F1&&key<=VK_F12)return L"F"+to_wstring(key-VK_F1+1);
 if(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)return L"Num"+to_wstring(key-VK_NUMPAD0);
 return wstring(1,wchar_t(key));
}
wstring basicName(int i){
 static const wchar_t* words[]={L"喜び",L"怒り",L"悲しみ",L"リラックス",L"驚き",L"通常"};
 return i==3&&model&&model->old?L"楽しさ":words[i];
}
wstring tagged(int slot,wstring name){
 if(!useKeys||!faceKeys[slot])return name;
 if(slot==3&&name==L"リラックス")name=L"安らぎ";
 return keyText(faceKeys[slot])+L" "+name;
}
void buttons(){
 for(int i=0;i<5;i++)EnableWindow(controls[100+i],model&&model->basic[i]>=0);

 for(int i=0;i<6;i++){
  SetWindowText(controls[100+i],tagged(i,basicName(i)).c_str());
  SetWindowText(controls[180+i],basicName(i).c_str());
 }
 for(int i=0;i<4;i++){
  string path=cfg["paths"][i];
  wstring s=to_wstring(i+1)+L"  "+(path.empty()?L"未登録":filesystem::u8path(path).stem().wstring());
  if(s.size()>11){s.resize(10);if(IS_HIGH_SURROGATE(s.back()))s.pop_back();s+=L"…";}
  SetWindowText(controls[10+i],s.c_str());
 }
 for(int i=0;i<6;i++){
  string name=model?cfg["models"][pathKey]["keys"][i].get<string>():"";
  
  SetWindowText(controls[40+i],name.empty()?L"未設定":tagged(6+i,wide(name)).c_str());
  SetWindowText(controls[186+i],(to_wstring(i+1)+L"  "+(name.empty()?L"未設定":wide(name))).c_str());
  EnableWindow(controls[40+i],!name.empty());
 }
}
HWND held=nullptr;
void releaseFace(){
 keyboardSlot=-1;HWND old=held;held=nullptr;chosen=-1;
 if(old){SendMessage(old,BM_SETSTATE,FALSE,0);if(GetCapture()==old)ReleaseCapture();}
 SetWindowText(controls[32],L"通常");
}
int faceForSlot(int slot){
 if(!model||slot<0||slot>11||slot==5)return -1;
 if(slot<5)return model->basic[slot];
 auto&assigned=cfg["models"][pathKey]["keys"][slot-6];
 for(int i=0;i<int(model->faces.size());i++)if(model->faces[i].name==assigned)return i;
 return -1;
}
void updateKeyFace(unsigned mask){
 if(held&&keyboardSlot<0)return;
 int next=-1,index=-1;
 if(!(mask&(1u<<5))){
  for(int i=0;i<12;i++)if(mask&(1u<<i)){
   index=faceForSlot(i);if(index>=0){next=i;break;}
  }
 }
 if(next==keyboardSlot&&chosen==index)return;
 if(keyboardSlot>=0)releaseFace();
 if(next<0)return;
 keyboardSlot=next;chosen=index;held=controls[next<5?100+next:40+next-6];
 SendMessage(held,BM_SETSTATE,TRUE,0);SetWindowText(controls[32],label(index).c_str());
}
template<typename Pressed> unsigned faceMask(Pressed pressed){
 unsigned mask=0;
 for(int i=0;i<12;i++){
  int vk=faceKeys[i];if(!vk)continue;
  bool hit=pressed(vk);
  if(!hit&&vk>='0'&&vk<='9'){
   int num=VK_NUMPAD0+(vk-'0');
   if(find(faceKeys,faceKeys+12,num)==faceKeys+12)hit=pressed(num);
  }
  if(hit)mask|=1u<<i;
 }
 return mask;
}
void checkFaceKeys(){
 unsigned mask=0;
 auto down=[](int vk){return (GetAsyncKeyState(vk)&0x8000)!=0;};
 if(model&&useKeys&&!IsWindowVisible(keyWindow)&&(otherApps||GetForegroundWindow()==win)
    &&!down(VK_CONTROL)&&!down(VK_MENU)&&!down(VK_LWIN)&&!down(VK_RWIN)){
  mask=faceMask(down);
 }
 updateKeyFace(mask);
}
LRESULT CALLBACK faceProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR id,DWORD_PTR){
 if(m==WM_LBUTTONDOWN||m==WM_LBUTTONDBLCLK||(m==WM_KEYDOWN&&w==VK_SPACE)){
  if(!model||!IsWindowEnabled(h)||(held==h&&keyboardSlot<0))return 0;
  releaseFace();int index=-1;
  if(id>=100)index=model->basic[id-100];
  else for(int i=0;i<int(model->faces.size());i++)if(model->faces[i].name==cfg["models"][pathKey]["keys"][id-40]){index=i;break;}
  if(index<0)return 0;
  if(m!=WM_KEYDOWN){SetFocus(h);SetCapture(h);}
  held=h;chosen=index;SendMessage(h,BM_SETSTATE,TRUE,0);SetWindowText(controls[32],label(index).c_str());
  return 0;
 }
 if(m==WM_LBUTTONUP||(m==WM_KEYUP&&w==VK_SPACE)){
  if(held==h)releaseFace();return 0;
 }
 if(held==h&&(m==WM_CAPTURECHANGED||m==WM_CANCELMODE||m==WM_KILLFOCUS||m==WM_DESTROY))releaseFace();
 return DefSubclassProc(h,m,w,l);
}
void readPose(){
 pose={};if(!model)return;
 auto&rec=cfg["models"][pathKey];
 const char*key=gpu.circle&&rec.contains("circlePose")?"circlePose":"pose";
 if(rec.contains(key)){auto&v=rec[key];pose={v.at(0),v.at(1),v.at(2),v.at(3),v.at(4)};}
}
void loadModel(string path,int slot){
 if(path.empty())return;
 if(!filesystem::is_regular_file(filesystem::u8path(path))){status(L"ファイルが見つかりません。再登録してください。");return;}
 remember();status(L"読み込み中…");UpdateWindow(controls[80]);SetCursor(LoadCursor(nullptr,IDC_WAIT));
 releaseFace();active=-1;ComboBox_ResetContent(controls[30]);gpu.c->ClearState();model.reset();gpu.c->Flush();
 SetWindowText(controls[32],L"通常");SetWindowText(controls[81],L"モデル未選択");pose={};
 try{
  double start=now();auto next=make_unique<Model>();next->load(gpu,wide(path));model=move(next);
  pathKey=path;active=slot;auto&record=cfg["models"][path];
  if(!record.contains("keys"))record["keys"]={"","","","","",""};
  readPose();
  for(int i=0;i<int(model->faces.size());i++)ComboBox_AddString(controls[30],label(i).c_str());
  if(slot>=0)cfg["paths"][slot]=path;
  save();SetWindowText(controls[81],filesystem::u8path(path).filename().c_str());
  int vowels=0;for(int i=0;i<5;i++)if(model->slots[i]>=0)vowels++;
  status(wstring(model->old?L"VRM 0.x":L"VRM 1.0")+L"    母音 "+to_wstring(vowels)+L"/5    表情 "+to_wstring(model->faces.size())+L" 件   MToon "+to_wstring(model->toonCount)+L"   髪 "+to_wstring(model->hairCount)+L"   読込 "+to_wstring(int(1000*(now()-start)))+L" ms");
 }catch(exception&e){model.reset();status(L"読込失敗  "+wide(e.what()));}
 buttons();SetCursor(LoadCursor(nullptr,IDC_ARROW));
}
void pick(int slot){
 wchar_t file[32768]{};OPENFILENAME o={sizeof o};o.hwndOwner=win;o.lpstrFilter=L"VRM モデル (*.vrm)\0*.vrm\0";o.lpstrFile=file;o.nMaxFile=32768;o.Flags=OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
 if(GetOpenFileName(&o))loadModel(filesystem::path(file).u8string(),slot);
}
int widths[]={854,1280,1920,720,1080},heights[]={480,720,1080,720,1080};
int rates[]={15,30,60};
void command(int id,int code){
 if(id==1)pick(-1);
 if(id>=10&&id<14){string s=cfg["paths"][id-10];if(s.empty())pick(id-10);else loadModel(s,id-10);}
 if(id>=14&&id<18)pick(id-14);
 if(id==20&&code==CBN_SELCHANGE){
  if(!mic.start(selected(20))){ComboBox_SetCurSel(controls[20],0);status(L"マイクを開けません。デバイスとWindowsの権限を確認してください。");}
 }

 if(id==31||id==105){releaseFace();ComboBox_SetCurSel(controls[30],-1);}
 if(id==73){remember();gpu.circle=ticked(73);cfg["circle"]=gpu.circle;readPose();save();}
 if(id>=46&&id<52&&model){cfg["models"][pathKey]["keys"][id-46]=selected(30)<0?"":model->faces.at(selected(30)).name;buttons();save();}
 if(id==60&&!ticked(61)){pose={};remember();}
 if(id==62)ShowWindow(canvas,ticked(62)?SW_SHOW:SW_HIDE);
 if(id==70&&code==CBN_SELCHANGE){int i=selected(70);gpu.size(widths[i],heights[i]);}
 if((id==70||id==71)&&code==CBN_SELCHANGE){cfg["resolution"]=selected(70);cfg["rate"]=selected(71);save();}
 if(id==75&&code==CBN_SELCHANGE){cfg["blinkInterval"]=selected(75);save();}
 if(id==63||id==64||id==74){cfg["hair"]=ticked(74);cfg["blink"]=ticked(63);cfg["motion"]=ticked(64);save();}
}
POINT lastPoint{};int drag=0;
LRESULT CALLBACK viewproc(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_CAPTURECHANGED)drag=0;
 if(!ticked(61)&&model){
  POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};
  if(m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN){lastPoint=p;drag=m==WM_LBUTTONDOWN?1:2;SetCapture(h);SetFocus(h);}
  if(m==WM_MOUSEMOVE&&drag){
   float dx=float(p.x-lastPoint.x),dy=float(p.y-lastPoint.y);lastPoint=p;
   if(drag==1){pose.yaw+=dx*.012f;pose.pitch=clamp(pose.pitch+dy*.01f,-1.5f,1.5f);}
   else{float scale=min(float(gpu.pw)/gpu.W,float(gpu.ph)/gpu.H);pose.x+=dx/(gpu.W*scale);pose.y-=dy/(gpu.H*scale);}
  }
  if(m==WM_LBUTTONUP||m==WM_RBUTTONUP){ReleaseCapture();remember();}
  if(m==WM_MOUSEWHEEL){float z=pose.zoom;pose.zoom=clamp(z*powf(1.12f,GET_WHEEL_DELTA_WPARAM(w)/120.f),.15f,15.f);pose.x*=pose.zoom/z;pose.y*=pose.zoom/z;remember();return 0;}
 }
 return DefWindowProc(h,m,w,l);
}

HBRUSH paper;
HWND lightWin=nullptr;
constexpr int lightDefaults[]={-35,35,105,35};
constexpr int lightMin[]={-90,-75,50,0}, lightMax[]={90,90,160,100};
void applyLight(bool persist){
 int v[4];
 for(int i=0;i<4;i++){
  v[i]=value(110+i);
  auto display=to_wstring(v[i])+(i<2?L"°":L"%");
  SetWindowText(controls[114+i],display.c_str());
 }
 bool enabled=ticked(118);
 if(enabled){
  float x=XMConvertToRadians(float(v[0])),y=XMConvertToRadians(float(v[1]));
  gpu.sunDir={sinf(x)*cosf(y),sinf(y),cosf(x)*cosf(y)};
  gpu.k.lighting={v[2]*.01f,v[3]*.01f,0,0};
 }else{
  gpu.sunDir={-.42f,.68f,.83f};gpu.k.lighting={1,0,0,0};
 }
 if(persist){
  cfg["lighting"]={v[0],v[1],v[2],v[3]};cfg["lightingOn"]=enabled;save();
 }
}
void resetLight(){
 for(int i=0;i<4;i++)SendMessage(controls[110+i],TBM_SETPOS,TRUE,lightDefaults[i]);
 Button_SetCheck(controls[118],BST_CHECKED);
}
LRESULT CALLBACK lightProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
 case WM_CTLCOLORSTATIC:SetBkMode((HDC)w,TRANSPARENT);SetTextColor((HDC)w,RGB(28,56,76));return (LRESULT)paper;
 case WM_HSCROLL:applyLight(LOWORD(w)!=TB_THUMBTRACK);return 0;
 case WM_COMMAND:
  if(LOWORD(w)==121){gpu.outline=ticked(121);cfg["outline"]=gpu.outline;save();return 0;}
  if(LOWORD(w)==119)resetLight();
  if(LOWORD(w)==118||LOWORD(w)==119)applyLight(true);
  if(LOWORD(w)==120)ShowWindow(h,SW_HIDE);
  return 0;
 }
 return DefWindowProc(h,m,w,l);
}
void setupLight(HINSTANCE ins){
 WNDCLASS wc{};wc.hInstance=ins;wc.lpfnWndProc=lightProc;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=paper;wc.lpszClassName=L"MadoLipLight";RegisterClass(&wc);
 DWORD style=WS_CAPTION|WS_SYSMENU;RECT rect={0,0,371,301};AdjustWindowRectEx(&rect,style,FALSE,WS_EX_TOOLWINDOW);
 lightWin=CreateWindowEx(WS_EX_TOOLWINDOW,wc.lpszClassName,L"ライト設定  |  MadoLip",style,0,0,rect.right-rect.left,rect.bottom-rect.top,win,nullptr,ins,nullptr);
 if(!lightWin)throw runtime_error("light window");
 auto put=[&](int id,LPCWSTR cls,LPCWSTR s,int x,int y,int width,int height,DWORD flags){
  HWND h=CreateWindow(cls,s,WS_CHILD|WS_VISIBLE|flags,x,y,width,height,lightWin,(HMENU)(INT_PTR)id,ins,nullptr);
  if(!h)throw runtime_error("light controls");
  if(id)controls[id]=h;
  SendMessage(h,WM_SETFONT,(WPARAM)font,TRUE);return h;
 };
 put(118,L"BUTTON",L"立体感を調整する",16,10,190,30,BS_AUTOCHECKBOX|WS_TABSTOP);
 put(119,L"BUTTON",L"初期値に戻す",236,10,117,30,WS_TABSTOP);
 const wchar_t* names[]={L"左右",L"高さ",L"明るさ",L"影の濃さ"};
 for(int i=0;i<4;i++){
  int y=53+i*43;put(0,L"STATIC",names[i],16,y,64,28,SS_CENTERIMAGE);
  HWND h=put(110+i,TRACKBAR_CLASS,L"",82,y,213,29,TBS_NOTICKS|WS_TABSTOP);
  SendMessage(h,TBM_SETRANGEMIN,FALSE,lightMin[i]);SendMessage(h,TBM_SETRANGEMAX,TRUE,lightMax[i]);
  put(114+i,L"STATIC",L"",296,y,56,28,SS_CENTERIMAGE|SS_RIGHT);
 }
 put(0,L"STATIC",L"左右は画面基準です。マイナスで左から照らします。",16,221,343,25,SS_CENTERIMAGE);
 put(121,L"BUTTON",L"MToon 輪郭線",16,256,208,31,BS_AUTOCHECKBOX|WS_TABSTOP);
 gpu.outline=cfg.value("outline",true);
 Button_SetCheck(controls[121],gpu.outline?BST_CHECKED:BST_UNCHECKED);
 put(120,L"BUTTON",L"閉じる",242,256,111,31,WS_TABSTOP);
 resetLight();
 if(cfg.contains("lighting")&&cfg["lighting"].is_array()&&cfg["lighting"].size()==4){
  for(int i=0;i<4;i++)if(cfg["lighting"][i].is_number_integer())
   SendMessage(controls[110+i],TBM_SETPOS,TRUE,clamp(cfg["lighting"][i].get<int>(),lightMin[i],lightMax[i]));
 }
 Button_SetCheck(controls[118],cfg.value("lightingOn",true)?BST_CHECKED:BST_UNCHECKED);
 applyLight(false);
}
HWND wipeWin=nullptr;
struct Swatch{LPCWSTR name;COLORREF rgb;};
constexpr Swatch colors16[]={
 {L"白",RGB(255,255,255)},{L"クリーム",RGB(255,244,207)},{L"薄桃",RGB(255,211,227)},{L"薄紫",RGB(228,218,255)},
 {L"水色",RGB(189,226,255)},{L"ミント",RGB(179,238,219)},{L"若草",RGB(202,230,159)},{L"黄",RGB(255,215,80)},
 {L"オレンジ",RGB(255,147,64)},{L"赤",RGB(222,54,67)},{L"ピンク",RGB(239,91,155)},{L"紫",RGB(126,82,196)},
 {L"青",RGB(38,97,205)},{L"緑",RGB(20,128,98)},{L"紺",RGB(32,46,81)},{L"黒",RGB(0,0,0)}
};
bool fineColors=false;
void colorMode(bool fine){
 fineColors=fine;
 for(int i=0;i<32;i++)ShowWindow(controls[210+i],fine?SW_HIDE:SW_SHOWNA);
 for(int i=0;i<6;i++)for(int base:{133,140,242})ShowWindow(controls[base+i],fine?SW_SHOWNA:SW_HIDE);
 SetWindowText(controls[248],fine?L"色見本に戻る":L"詳細設定（RGB）");
 InvalidateRect(wipeWin,nullptr,TRUE);
}
void drawColorButton(const DRAWITEMSTRUCT& item){
 int n=int(item.CtlID)-210;auto s=colors16[n%16];
 bool selectedColor=n<16?(gpu.fillCircle&&gpu.fillRGB==s.rgb):(gpu.ring&&gpu.ringRGB==s.rgb);
 auto dc=item.hDC;RECT rect=item.rcItem;
 SetDCBrushColor(dc,s.rgb);FillRect(dc,&rect,(HBRUSH)GetStockObject(DC_BRUSH));
 int brightness=299*GetRValue(s.rgb)+587*GetGValue(s.rgb)+114*GetBValue(s.rgb);
 COLORREF ink=brightness>150000?RGB(20,32,50):RGB(255,255,255);
 SetTextColor(dc,ink);SetBkMode(dc,TRANSPARENT);
 SetDCBrushColor(dc,selectedColor?ink:RGB(181,192,204));FrameRect(dc,&rect,(HBRUSH)GetStockObject(DC_BRUSH));
 if(selectedColor){InflateRect(&rect,-1,-1);FrameRect(dc,&rect,(HBRUSH)GetStockObject(DC_BRUSH));}
 if(item.itemState&ODS_SELECTED)OffsetRect(&rect,1,1);
 wstring caption=wstring(selectedColor?L"✓ ":L"")+s.name;
 auto old=SelectObject(dc,font);DrawText(dc,caption.c_str(),-1,&rect,DT_CENTER|DT_VCENTER|DT_SINGLELINE);SelectObject(dc,old);
 if(item.itemState&ODS_FOCUS){InflateRect(&rect,-3,-3);DrawFocusRect(dc,&rect);}
}
void enableColor(int group){
 if(group)Button_SetCheck(controls[132],BST_CHECKED);
 else {Button_SetCheck(controls[130],BST_UNCHECKED);Button_SetCheck(controls[131],BST_CHECKED);}
}
void applyWipe(bool persist){
 gpu.fillCircle=ticked(131);gpu.ring=ticked(132);gpu.ringSize=value(139);
 gpu.fillRGB=RGB(value(133),value(134),value(135));
 gpu.ringRGB=RGB(value(136),value(137),value(138));
 for(int i=0;i<7;i++){
  auto s=to_wstring(value(133+i));if(i==6)s+=L" px";
  SetWindowText(controls[140+i],s.c_str());
 }
 for(int i=0;i<2;i++)InvalidateRect(controls[147+i],nullptr,TRUE);
 for(int i=0;i<32;i++)InvalidateRect(controls[210+i],nullptr,FALSE);
 if(persist){
  cfg["wipeFill"]=gpu.fillCircle;cfg["wipeRing"]=gpu.ring;
  cfg["fillRGB"]=int(gpu.fillRGB);cfg["ringRGB"]=int(gpu.ringRGB);
  cfg["ringSize"]=gpu.ringSize;save();
 }
}

void pickColor(int n,bool persist){
 int group=n/16;auto rgb=colors16[n%16].rgb;
 for(int i=0;i<3;i++)SendMessage(controls[133+3*group+i],TBM_SETPOS,TRUE,(rgb>>(8*i))&255);
 enableColor(group);applyWipe(persist);
}
LRESULT CALLBACK wipeProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
 case WM_CTLCOLORSTATIC:{
  HDC dc=(HDC)w;
  if((HWND)l==controls[147]||(HWND)l==controls[148]){
   SetDCBrushColor(dc,(HWND)l==controls[147]?gpu.fillRGB:gpu.ringRGB);
   return (LRESULT)GetStockObject(DC_BRUSH);
  }
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,RGB(28,56,76));return (LRESULT)paper;
 }
 case WM_COMMAND:

  if(LOWORD(w)==248){colorMode(!fineColors);return 0;}
  if(LOWORD(w)>=210&&LOWORD(w)<242){pickColor(LOWORD(w)-210,true);return 0;}
  if(LOWORD(w)==149)ShowWindow(h,SW_HIDE);
  if(LOWORD(w)>=130&&LOWORD(w)<=132)applyWipe(true);
  return 0;

 case WM_DRAWITEM:if(w>=210&&w<242){drawColorButton(*(DRAWITEMSTRUCT*)l);return TRUE;}break;
 case WM_HSCROLL:{
  int id=GetDlgCtrlID((HWND)l);
  if(id>=133&&id<139)enableColor(id>=136);
  applyWipe(LOWORD(w)!=TB_THUMBTRACK);return 0;
 }
 }
 return DefWindowProc(h,m,w,l);
}
void setupWipe(HINSTANCE ins){
 WNDCLASS wc{};wc.hInstance=ins;wc.lpfnWndProc=wipeProc;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=paper;wc.lpszClassName=L"MadoLipWipe";RegisterClass(&wc);
 DWORD style=WS_CAPTION|WS_SYSMENU;RECT rect={0,0,414,499};AdjustWindowRectEx(&rect,style,FALSE,WS_EX_TOOLWINDOW);
 wipeWin=CreateWindowEx(WS_EX_TOOLWINDOW,wc.lpszClassName,L"ワイプの背景と縁  |  MadoLip",style,0,0,rect.right-rect.left,rect.bottom-rect.top,win,nullptr,ins,nullptr);
 if(!wipeWin)throw runtime_error("wipe window");
 auto put=[&](int id,LPCWSTR cls,LPCWSTR s,int x,int y,int width,int height,DWORD flags=0){
  HWND child=CreateWindow(cls,s,WS_CHILD|WS_VISIBLE|flags,x,y,width,height,wipeWin,(HMENU)(INT_PTR)id,ins,nullptr);
  if(!child)throw runtime_error("wipe controls");
  if(id)controls[id]=child;
  SendMessage(child,WM_SETFONT,(WPARAM)font,TRUE);return child;
 };
 put(0,L"STATIC",L"色を押すと「丸型ワイプ」に反映されます。",16,11,391,24);
 put(0,L"STATIC",L"背景",16,48,52,24);
 put(130,L"BUTTON",L"透過",77,44,75,26,WS_TABSTOP|WS_GROUP|BS_AUTORADIOBUTTON);
 put(131,L"BUTTON",L"色付き",156,44,93,26,WS_TABSTOP|BS_AUTORADIOBUTTON);
 put(132,L"BUTTON",L"縁を付ける",16,229,180,28,WS_TABSTOP|WS_GROUP|BS_AUTOCHECKBOX);
 bool fill=cfg.value("wipeFill",false);
 Button_SetCheck(controls[fill?131:130],BST_CHECKED);
 Button_SetCheck(controls[132],cfg.value("wipeRing",false)?BST_CHECKED:BST_UNCHECKED);
 put(147,L"STATIC",L"",300,44,96,26,WS_BORDER);
 put(148,L"STATIC",L"",300,229,96,26,WS_BORDER);
 int colors[]={cfg.value("fillRGB",int(gpu.fillRGB)),cfg.value("ringRGB",int(gpu.ringRGB))};
 LPCWSTR labels[]={L"赤",L"緑",L"青"};
 for(int i=0;i<7;i++){
  int y=i==6?415:i<3?87+i*43:272+(i-3)*43;
  put(i==6?0:242+i,L"STATIC",i==6?L"太さ":labels[i%3],18,y,49,24,SS_CENTERIMAGE);
  HWND h=put(133+i,TRACKBAR_CLASS,L"",65,y,260,27,TBS_NOTICKS|WS_TABSTOP);
  SendMessage(h,TBM_SETRANGE,FALSE,MAKELPARAM(i==6?1:0,i==6?32:255));
  int val=i==6?clamp(cfg.value("ringSize",6),1,32):((colors[i/3]>>(8*(i%3)))&255);
  SendMessage(h,TBM_SETPOS,TRUE,val);
  put(140+i,L"STATIC",L"",331,y,65,24,SS_CENTERIMAGE|SS_RIGHT);
 }

 for(int n=0;n<32;n++){
  int i=n%16;
  put(210+n,L"BUTTON",colors16[i].name,16+i%4*96,(n<16?78:263)+i/4*36,92,32,BS_OWNERDRAW|WS_TABSTOP);
 }
 put(248,L"BUTTON",L"詳細設定（RGB）",16,456,161,31,WS_TABSTOP);
 put(149,L"BUTTON",L"閉じる",283,456,113,31,WS_TABSTOP);
 colorMode(false);
 applyWipe(false);
}
vector<int> keyChoices;
void selectKeyRows(){
 for(int i=0;i<12;i++){
  auto it=find(keyChoices.begin(),keyChoices.end(),faceKeys[i]);
  ComboBox_SetCurSel(controls[160+i],int(it-keyChoices.begin()));
 }
}
void storeKeys(){
 cfg["faceKeys"]=vector<int>(faceKeys,faceKeys+12);
 cfg["useKeys"]=useKeys;cfg["otherApps"]=otherApps;
 selectKeyRows();buttons();save();
}
bool assignKey(int slot,int key){
 for(int i=0;i<12;i++)if(key&&i!=slot&&faceKeys[i]==key)return false;
 faceKeys[slot]=key;return true;
}
LRESULT CALLBACK keyProc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
 case WM_CLOSE:ShowWindow(h,SW_HIDE);return 0;
 case WM_CTLCOLORSTATIC:SetBkMode((HDC)w,TRANSPARENT);SetTextColor((HDC)w,RGB(28,56,76));return (LRESULT)paper;
 case WM_COMMAND:{
  int id=LOWORD(w);
  if(id==175){ShowWindow(h,SW_HIDE);return 0;}
  if(id>=160&&id<172){
   if(HIWORD(w)!=CBN_SELCHANGE)return 0;
   int pos=selected(id);if(pos<0||pos>=int(keyChoices.size()))return 0;
   if(!assignKey(id-160,keyChoices[pos])){
    selectKeyRows();SetWindowText(controls[176],L"使用中のキーです。先に元の割り当てを「なし」にしてください。");return 0;
   }
  }else if(id==172)useKeys=ticked(172);
  else if(id==173)otherApps=ticked(173);
  else if(id==174)copy_n(defaultKeys,12,faceKeys);
  else return 0;
  SetWindowText(controls[176],L"数字はテンキーでも有効です。Num 指定を優先します（Num Lock ON）。");
  storeKeys();return 0;
 }
 }
 return DefWindowProc(h,m,w,l);
}
void setupKeys(HINSTANCE ins){
 WNDCLASS wc{};wc.hInstance=ins;wc.lpfnWndProc=keyProc;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=paper;wc.lpszClassName=L"MadoLipKeys";RegisterClass(&wc);
 DWORD style=WS_CAPTION|WS_SYSMENU;RECT rect={0,0,500,427};AdjustWindowRectEx(&rect,style,FALSE,WS_EX_TOOLWINDOW);
 keyWindow=CreateWindowEx(WS_EX_TOOLWINDOW,wc.lpszClassName,L"表情キー設定  |  MadoLip",style,0,0,rect.right-rect.left,rect.bottom-rect.top,win,nullptr,ins,nullptr);
 if(!keyWindow)throw runtime_error("key window");
 auto put=[&](int id,LPCWSTR cls,LPCWSTR s,int x,int y,int width,int height,DWORD flags=0){
  auto h=CreateWindow(cls,s,WS_CHILD|WS_VISIBLE|flags,x,y,width,height,keyWindow,(HMENU)(INT_PTR)id,ins,nullptr);
  if(!h)throw runtime_error("key control");
  if(id)controls[id]=h;
  SendMessage(h,WM_SETFONT,(WPARAM)font,TRUE);return h;
 };
 useKeys=cfg.value("useKeys",true);otherApps=cfg.value("otherApps",false);
 Button_SetCheck(put(172,L"BUTTON",L"表情キーを使う",14,10,165,30,BS_AUTOCHECKBOX|WS_TABSTOP),useKeys?BST_CHECKED:BST_UNCHECKED);
 Button_SetCheck(put(173,L"BUTTON",L"他のアプリを操作中も有効",192,10,290,30,BS_AUTOCHECKBOX|WS_TABSTOP),otherApps?BST_CHECKED:BST_UNCHECKED);
 put(0,L"STATIC",L"設定画面を閉じると、キーを押している間だけ表情が変わります。",14,47,475,23);
 put(0,L"STATIC",L"基本表情",14,80,210,24);
 put(0,L"STATIC",L"自由表情  1〜6",254,80,215,24);
 keyChoices.push_back(0);
 for(int k='0';k<='9';k++)keyChoices.push_back(k);
 for(int k=VK_NUMPAD0;k<=VK_NUMPAD9;k++)keyChoices.push_back(k);
 for(int k=VK_F1;k<=VK_F12;k++)keyChoices.push_back(k);
 for(int k='A';k<='Z';k++)keyChoices.push_back(k);
 copy_n(defaultKeys,12,faceKeys);
 if(cfg.contains("faceKeys")&&cfg["faceKeys"].is_array()&&cfg["faceKeys"].size()==12){
  fill_n(faceKeys,12,0);
  for(int i=0;i<12;i++)if(cfg["faceKeys"][i].is_number_integer()){
   int k=cfg["faceKeys"][i];if(find(keyChoices.begin(),keyChoices.end(),k)!=keyChoices.end())assignKey(i,k);
  }
 }
 for(int i=0;i<12;i++){
  int x=i<6?14:254,y=106+(i%6)*34;
  put(180+i,L"STATIC",L"",x,y,128,25,SS_CENTERIMAGE|SS_ENDELLIPSIS|SS_NOPREFIX);
  HWND h=put(160+i,L"COMBOBOX",L"",x+132,y,92,235,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);
  for(int k:keyChoices)ComboBox_AddString(h,keyText(k).c_str());
 }
 selectKeyRows();
 put(176,L"STATIC",L"数字はテンキーでも有効です。Num 指定を優先します（Num Lock ON）。",14,315,480,23);
 put(0,L"STATIC",L"ゲームや文字入力にも同じキーが届きます。重複にご注意ください。",14,343,479,23);
 put(174,L"BUTTON",L"キーを初期値に戻す",14,380,173,32,WS_TABSTOP);
 put(175,L"BUTTON",L"閉じる",360,380,122,32,WS_TABSTOP);
}
void showLight(HWND lightWin){
 RECT a,b;GetWindowRect(win,&a);GetWindowRect(lightWin,&b);
 MONITORINFO info={sizeof info};GetMonitorInfo(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&info);
 auto wa=info.rcWork;int w=b.right-b.left,h=b.bottom-b.top;
 int x=a.right+6+w<=wa.right?a.right+6:a.right-w-12;
 SetWindowPos(lightWin,HWND_TOP,max(int(wa.left),min(x,int(wa.right)-w)),max(int(wa.top),min(int(a.top)+42,int(wa.bottom)-h)),0,0,SWP_NOSIZE|SWP_SHOWWINDOW);
}

LRESULT CALLBACK proc(HWND h,UINT m,WPARAM w,LPARAM l){
 try{
 switch(m){
 case WM_ACTIVATE:if(LOWORD(w)==WA_INACTIVE&&held)releaseFace();break;
 case WM_COMMAND:if(LOWORD(w)==159){releaseFace();showLight(keyWindow);return 0;}if(LOWORD(w)==109||LOWORD(w)==129){showLight(LOWORD(w)==109?lightWin:wipeWin);return 0;}command(LOWORD(w),HIWORD(w));return 0;
 case WM_HSCROLL:if(LOWORD(w)==TB_ENDTRACK){cfg["gain"]=value(21);cfg["strength"]=value(65);save();}return 0;
 case WM_CTLCOLORSTATIC:SetBkMode((HDC)w,TRANSPARENT);SetTextColor((HDC)w,RGB(28,56,76));return (LRESULT)paper;
 case WM_MOUSEWHEEL:if(WindowFromPoint({GET_X_LPARAM(l),GET_Y_LPARAM(l)})==canvas)return SendMessage(canvas,m,w,l);break;
 case WM_CLOSE:remember();DestroyWindow(h);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 }catch(exception&e){MessageBoxA(h,e.what(),"MadoLip",MB_ICONERROR);}
 return DefWindowProc(h,m,w,l);
}
void layout(HINSTANCE ins,bool hidden){
 InitCommonControls();paper=CreateSolidBrush(RGB(242,246,249));
 WNDCLASS wc{};wc.lpfnWndProc=proc;wc.hInstance=ins;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=paper;wc.lpszClassName=L"MadoLipWindow";RegisterClass(&wc);
 wc.lpfnWndProc=viewproc;wc.lpszClassName=L"MadoLipPreview";wc.hbrBackground=(HBRUSH)GetStockObject(BLACK_BRUSH);RegisterClass(&wc);
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
 RECT r={0,0,988,612};AdjustWindowRect(&r,style,FALSE);
 win=CreateWindow(L"MadoLipWindow",L"MadoLip  |  VRM リップシンク",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,ins,nullptr);
 if(!win)throw runtime_error("window");
 auto fontOf=[](int size,int weight){return CreateFont(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Yu Gothic UI");};
 font=fontOf(15,400);titleFont=fontOf(17,700);
 auto make=[&](int id,LPCWSTR cls,LPCWSTR txt,int x,int y,int width,int height,DWORD extra=0){
  HWND h=CreateWindow(cls,txt,WS_CHILD|WS_VISIBLE|extra,x,y,width,height,win,(HMENU)(INT_PTR)id,ins,nullptr);if(!h)throw runtime_error("control "+to_string(id));
  if(id>0)controls[id]=h;SendMessage(h,WM_SETFONT,(WPARAM)(id==-1?titleFont:font),TRUE);return h;
 };
 auto text=[&](int x,int y,int w,LPCWSTR s,int id=0){make(id,L"STATIC",s,x,y,w,25,SS_CENTERIMAGE|SS_ENDELLIPSIS|SS_NOPREFIX);};
 auto btn=[&](int id,int x,int y,int w,LPCWSTR s){make(id,L"BUTTON",s,x,y,w,31,WS_TABSTOP);};
 auto box=[&](int id,int x,int y,int w,LPCWSTR s,bool on){Button_SetCheck(make(id,L"BUTTON",s,x,y,w,25,BS_AUTOCHECKBOX|WS_TABSTOP),on?BST_CHECKED:BST_UNCHECKED);};
 auto combo=[&](int id,int x,int y,int w,initializer_list<LPCWSTR> items,int index=0){
  auto h=make(id,L"COMBOBOX",L"",x,y,w,280,CBS_DROPDOWNLIST|WS_VSCROLL|WS_TABSTOP);for(auto s:items)ComboBox_AddString(h,s);ComboBox_SetCurSel(h,index);
 };
 auto bar=[&](int id,int x,int y,int w,int init){auto h=make(id,TRACKBAR_CLASS,L"",x,y,w,29,TBS_NOTICKS);SendMessage(h,TBM_SETPOS,TRUE,init);};
 text(18,13,109,L"MadoLip",-1);text(130,13,338,L"モデル未選択",81);btn(1,476,10,136,L"VRM を開く…");
 canvas=make(90,L"MadoLipPreview",L"",18,54,594,334);
 text(18,395,407,L"左ドラッグ  回転     右ドラッグ  移動     ホイール  拡大縮小");
 box(61,417,395,91,L"ロック",false);btn(60,509,392,103,L"位置リセット");
 text(18,434,221,L"登録モデル",-1);text(240,434,370,L"各枠の … から登録・変更できます");
 for(int i=0;i<4;i++){btn(10+i,18+i*150,466,112,L"");btn(14+i,131+i*150,466,31,L"…");}
 text(18,547,594,L"VRM を開くか、空いている登録枠を選択してください。",80);
 
 text(18,577,259,L"待機中",82);box(62,435,577,176,L"プレビューを表示",true);
 gpu.circle=cfg.value("circle",false);box(73,285,577,144,L"丸型ワイプ",gpu.circle);
 text(18,510,75,L"基本表情",-1);
 const wchar_t* names[]={L"喜び",L"怒り",L"悲しみ",L"リラックス",L"驚き",L"通常"};
 for(int i=0;i<6;i++){btn(100+i,96+i*87,507,82,names[i]);if(i<5&&!SetWindowSubclass(controls[100+i],faceProc,100+i,0))throw runtime_error("button");}
 
 const int x=636;
 text(x,12,150,L"マイク",-1);text(801,12,165,L"",83);
 combo(20,x,44,332,{L"オフ",L"Windows の既定の入力"});
 for(UINT i=0;i<waveInGetNumDevs();i++){WAVEINCAPS dev{};if(!waveInGetDevCaps(i,&dev,sizeof dev))ComboBox_AddString(controls[20],dev.szPname);else ComboBox_AddString(controls[20],L"利用不可");}
 text(x,78,61,L"感度");bar(21,699,78,269,cfg.value("gain",50));
 text(x,116,100,L"自由表情",-1);text(740,116,120,L"通常",32);btn(31,861,113,107,L"通常に戻す");
 combo(30,x,152,332,{});
 text(x,182,187,L"＋ で表情を割り当て");make(159,L"BUTTON",L"表情キー設定…",830,181,138,26,WS_TABSTOP);setupKeys(ins);
 for(int i=0;i<6;i++){int xx=x+i%2*170,y=211+i/2*35;btn(40+i,xx,y,129,L"");if(!SetWindowSubclass(controls[40+i],faceProc,40+i,0))throw runtime_error("button");btn(46+i,xx+130,y,32,L"＋");}
 text(x,322,155,L"自動モーション",-1);box(74,803,322,160,L"髪の揺れ",cfg.value("hair",true));
 box(63,x,353,93,L"まばたき",cfg.value("blink",true));combo(75,730,353,100,{L"自動",L"1 秒",L"2 秒",L"3 秒",L"4 秒",L"5 秒",L"6 秒",L"8 秒",L"10 秒",L"15 秒"},clamp(cfg.value("blinkInterval",0),0,9));box(64,840,353,128,L"呼吸・揺れ",cfg.value("motion",true));
 text(x,392,61,L"強さ");bar(65,699,392,269,cfg.value("strength",48));
 text(x,436,155,L"Spout2  /  MadoLip",-1);box(72,803,436,163,L"送信する",false);
 text(x,473,190,L"出力サイズ");text(840,473,126,L"フレームレート");
 combo(70,x,503,192,{L"854 × 480",L"1280 × 720",L"1920 × 1080",L"720 × 720",L"1080 × 1080"},clamp(cfg.value("resolution",1),0,4));
 combo(71,840,503,128,{L"15 fps",L"30 fps",L"60 fps"},clamp(cfg.value("rate",1),0,2));
 btn(129,x,555,197,L"ワイプの背景と縁…");setupWipe(ins);btn(109,844,555,124,L"ライト設定…");setupLight(ins);
 buttons();gpu.init(canvas,594,334);int i=selected(70);gpu.size(widths[i],heights[i]);
 if(!hidden)ShowWindow(win,SW_SHOW);
}
int WINAPI wWinMain(HINSTANCE ins,HINSTANCE,PWSTR args,int){
 CoInitialize(nullptr);bool smoke=wstring(args)==L"--check";
 try{
 if(wstring(args)==L"--test")return test(CreateWindow(L"STATIC",L"",WS_POPUP,0,0,640,360,nullptr,nullptr,nullptr,nullptr));
 wchar_t path[32768];GetModuleFileName(nullptr,path,32768);config=filesystem::path(path).parent_path()/L"MadoLip.json";
 if(!smoke){ifstream f(config);if(f)cfg=J::parse(f,nullptr,false);}
 if(!cfg.is_object())cfg=J::object();
 if(!cfg["paths"].is_array()||cfg["paths"].size()!=4)cfg["paths"]={"","","",""};
 layout(ins,smoke);
 if(smoke){
  gpu.begin();gpu.finish(false,true);
  auto expect=[](bool ok){if(!ok)throw runtime_error("hold check");};
  model=make_unique<Model>();model->faces.push_back(Face{"happy"});model->basic[0]=0;
  pathKey="mock";cfg["models"][pathKey]["keys"]={"happy","","","","",""};buttons();
  expect(!IsWindowEnabled(controls[101]));

  expect(Model::surpriseName("Surprised")&&Model::surpriseName("SURPRISE")&&Model::surpriseName("びっくり")&&Model::surpriseName("驚き")&&!Model::surpriseName("Fcl_EYE_Surprised"));
  model->basic[4]=0;buttons();
  expect(IsWindowEnabled(controls[104]));
  updateKeyFace(faceMask([](int vk){return vk==53;}));expect(chosen==0&&keyboardSlot==4);
  updateKeyFace(0);expect(chosen==-1);
  updateKeyFace(faceMask([](int vk){return vk==VK_NUMPAD5;}));expect(chosen==0&&keyboardSlot==4);
  updateKeyFace(0);expect(chosen==-1);
  SendMessage(controls[104],WM_LBUTTONDOWN,MK_LBUTTON,0);expect(chosen==0);
  SendMessage(controls[104],WM_LBUTTONUP,0,0);expect(chosen==-1);
  expect(faceKeys[0]=='1'&&faceKeys[5]=='0'&&faceKeys[6]==VK_F1&&useKeys&&!otherApps);
  updateKeyFace(1);expect(chosen==0&&keyboardSlot==0);
  updateKeyFace(1|32);expect(chosen==-1);
  updateKeyFace(64);expect(chosen==0&&keyboardSlot==6);
  updateKeyFace(0);expect(chosen==-1&&held==nullptr);
  expect(!assignKey(6,'1')&&assignKey(6,VK_NUMPAD7)&&assignKey(6,0)&&assignKey(6,VK_F1));
  for(int id:{40,100}){
   auto h=controls[id];SendMessage(h,WM_LBUTTONDOWN,MK_LBUTTON,MAKELPARAM(4,4));expect(chosen==0);
   SendMessage(h,WM_LBUTTONUP,0,MAKELPARAM(500,500));expect(chosen==-1);
   SendMessage(h,WM_LBUTTONDOWN,MK_LBUTTON,0);SendMessage(win,WM_ACTIVATE,WA_INACTIVE,0);expect(chosen==-1);
   SendMessage(h,WM_LBUTTONDOWN,MK_LBUTTON,0);SendMessage(h,WM_CANCELMODE,0,0);expect(chosen==-1);
  }
  Renderer &r=gpu;
  Vertex tri[3]{};tri[0].p={-1,-1,0};tri[1].p={3,-1,0};tri[2].p={-1,3,0};
  for(auto&v:tri)v.normal={0,0,1};
  auto vb=r.buffer(sizeof tri,D3D11_BIND_VERTEX_BUFFER,tri);
  auto c=r.c.Get();
  D3D11_TEXTURE2D_DESC desc;r.out->GetDesc(&desc);desc.BindFlags=desc.MiscFlags=0;desc.Usage=D3D11_USAGE_STAGING;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
  ComPtr<ID3D11Texture2D>st;check(r.d->CreateTexture2D(&desc,nullptr,&st));

  expect(value(110)==-35&&gpu.sunDir.x<0&&gpu.sunDir.y>0);
  SendMessage(controls[110],TBM_SETPOS,TRUE,65);SendMessage(controls[111],TBM_SETPOS,TRUE,-30);applyLight(false);
  expect(gpu.sunDir.x>0&&gpu.sunDir.y<0);
  Button_SetCheck(controls[118],BST_UNCHECKED);applyLight(false);expect(gpu.k.lighting.y==0&&gpu.k.lighting.x==1);
  resetLight();applyLight(false);expect(value(110)==-35&&value(112)==105);
  for(int pass=0;pass<5;pass++){
   float radius=pass==1?360.f:0.f;
   r.k.lighting={pass==2?.5f:1.f,pass>=3?1.f:0.f,0,0};
 
   r.begin();r.k.vp=r.k.bones[0]=XMMatrixIdentity();r.k.color={1,1,1,1};r.k.opt={0,640,360,radius};
   r.k.light={0,0,(radius>0||pass==3)?-1.f:1.f,0};r.k.shade={.25f,.25f,.25f,.9f};
   r.update(r.cb.Get(),&r.k,208);
   UINT stride=sizeof(Vertex),zero=0;c->IASetVertexBuffers(0,1,vb.GetAddressOf(),&stride,&zero);
   c->PSSetShaderResources(0,1,r.white.GetAddressOf());c->PSSetShaderResources(1,1,r.white.GetAddressOf());c->Draw(3,0);r.finish(false,false);
   c->CopyResource(st.Get(),r.out.Get());D3D11_MAPPED_SUBRESOURCE m;check(c->Map(st.Get(),0,D3D11_MAP_READ,0,&m));
   int wrong=0;
   for(int y=0;y<720;y++)for(int x=0;x<1280;x++){
    float a=x+.5f-640,b=y+.5f-360;
    bool inside=radius==0||a*a+b*b<=radius*radius;
    BYTE*pixel=(BYTE*)m.pData+y*m.RowPitch+x*4;
    int expected[]={255,64,128,14,255};
    if(pixel[3]!=(inside?255:0)||abs(int(pixel[0])-(inside?expected[pass]:0))>1)wrong++;
   }
   c->Unmap(st.Get(),0);if(wrong)throw runtime_error("circle / toon pixels "+to_string(wrong));
  }
  model->nodes.resize(1);model->nodes[0].base=XMMatrixIdentity();model->nodes[0].hair=1;model->order={0};
  model->animate(1,1);expect(abs(XMVectorGetY(model->nodes[0].world.r[0]))>.001f);
  model->hairOn=false;model->animate(1,1);expect(XMVectorGetY(model->nodes[0].world.r[0])==0);
  expect(ticked(121)&&r.outline);
  Model outlineTest;outlineTest.height=2;outlineTest.center=0;
  outlineTest.nodes.resize(1);outlineTest.nodes[0].base=XMMatrixIdentity();outlineTest.order={0};
  Part part{};part.node=0;part.color={1,1,1,1};part.tex=part.shadeTex=r.white;part.shade={1,1,1,.9f};
  part.ink={0,0,0};part.width=.02f;part.count=6;
  Vertex hull[3]{};hull[0].p={-.5f,-.5f,0};hull[1].p={.5f,-.5f,0};hull[2].p={0,.5f,0};
  for(auto&v:hull)v.normal={v.p.x,v.p.y,0};
  UINT indices[]={0,1,2,2,1,0};
  part.vb=r.buffer(sizeof hull,D3D11_BIND_VERTEX_BUFFER,hull);
  part.ib=r.buffer(sizeof indices,D3D11_BIND_INDEX_BUFFER,indices);
  outlineTest.parts.push_back(move(part));float silent[5]{};
  for(int mode:{0,1,2}){
   r.outline=mode!=0;if(mode==2)outlineTest.parts[0].width=0;
   r.begin();outlineTest.draw(r,Pose{},0,0,0,-1,silent);r.finish(false,false);
   c->CopyResource(st.Get(),r.out.Get());D3D11_MAPPED_SUBRESOURCE mapped;
   check(c->Map(st.Get(),0,D3D11_MAP_READ,0,&mapped));int black=0,face=0;
   for(int y=0;y<720;y++)for(int x=0;x<1280;x++){
    auto px=(BYTE*)mapped.pData+y*mapped.RowPitch+x*4;
    if(px[3]){if(px[0]==0)black++;else face++;}
   }
   c->Unmap(st.Get(),0);
   if(face<60000||(mode?black==0:black!=0))throw runtime_error("outline pixels "+to_string(mode)+" "+to_string(black)+" "+to_string(face));
  }
  expect(!r.fillCircle&&!r.ring);
  for(int i=0;i<6;i++){
   int key=defaultKeys[i];
   expect(faceMask([&](int k){return k==key;})==(1u<<i));
   expect(faceMask([&](int k){return k==VK_NUMPAD0+key-48;})==(1u<<i));
  }
  expect(assignKey(6,VK_NUMPAD1));
  expect(faceMask([](int k){return k==VK_NUMPAD1;})==64);
  expect(faceMask([](int k){return k==49;})==1);
  expect(assignKey(6,VK_F1));
  for(int i=0;i<16;i++){
   pickColor(i,false);expect(r.fillCircle&&r.fillRGB==colors16[i].rgb);
   pickColor(16+15-i,false);expect(r.ring&&r.ringRGB==colors16[15-i].rgb&&r.fillRGB==colors16[i].rgb);
  }
  colorMode(true);expect(fineColors);colorMode(false);expect(!fineColors);
  for(int state=0;state<5;state++){
   r.circle=state!=4;r.fillCircle=(state&1)||state==4;r.ring=(state&2)||state==4;
   r.fillRGB=RGB(20,50,120);r.ringRGB=RGB(255,130,60);r.ringSize=8;
   r.begin();r.finish(false,false);c->CopyResource(st.Get(),r.out.Get());D3D11_MAPPED_SUBRESOURCE mp;
   check(c->Map(st.Get(),0,D3D11_MAP_READ,0,&mp));int errors=0;
   for(int y=0;y<720;y++)for(int x=0;x<1280;x++){
    float dx=x+.5f-640,dy=y+.5f-360,d2=dx*dx+dy*dy;
    bool inside=r.circle&&d2<=360*360,edge=inside&&r.ring&&d2>=352*352,solid=inside&&r.fillCircle;
    auto px=(BYTE*)mp.pData+y*mp.RowPitch+x*4;
    if(px[3]!=(edge||solid?255:0)||px[2]!=(edge?255:solid?20:0)||px[1]!=(edge?130:solid?50:0)||px[0]!=(edge?60:solid?120:0))errors++;
   }
   c->Unmap(st.Get(),0);if(errors)throw runtime_error("wipe pixels "+to_string(state)+" count "+to_string(errors));
  }
  ofstream("check.log")<<"UI + hold + release outside + deactivate + cancel + circle + toon + hair + lighting + outline + wipe fill/ring + expression keys + numpad + palette + surprise OK";return 0;
 }
 int lastInterval=-1;const int periods[]={0,1,2,3,4,5,6,8,10,15};
 double start=now(),next=start,stamp=start,nextBlink=3.1;int frames=0;bool running=true;
 timeBeginPeriod(1);
 while(running){
  MSG msg;while(PeekMessage(&msg,nullptr,0,0,PM_REMOVE)){
   if(msg.message==WM_QUIT){running=false;break;}
   TranslateMessage(&msg);DispatchMessage(&msg);
  }
  if(!running)break;
  double current=now();
  if(current>=next){
   bool show=ticked(62)&&!IsIconic(win),send=ticked(72);
   checkFaceKeys();mic.poll(value(21));float t=float(current-start);
   
   int interval=periods[clamp(selected(75),0,9)];
   if(lastInterval!=interval){nextBlink=t+(interval?interval:3.1);lastInterval=interval;}
   if(t>nextBlink+.13)nextBlink=interval?(nextBlink+interval<t?t+interval:nextBlink+interval):t+2.6+rand()*2.9/RAND_MAX;
   float blink=ticked(63)?max(0.f,1-abs(t-float(nextBlink))/.092f):0;
   if(send||gpu.sending||show){
    gpu.begin();if(model)model->hairOn=ticked(74);if(model)model->draw(gpu,pose,t,ticked(64)?value(65)*.01f:0,blink,chosen,mic.mouth);
    gpu.finish(send,show);frames++;
   }
   if(current-stamp>.5){
    wstring state=send?(gpu.sending?L"Spout2  送信中":L"Spout2  送信失敗"):L"Spout2  オフ";
    SetWindowText(controls[82],(state+L"      "+to_wstring(int(frames/(current-stamp)+.5))+L" fps").c_str());
    SetWindowText(controls[83],mic.h?(L"入力  "+to_wstring(min(100,int(mic.level*1000)))+L" %").c_str():L"入力オフ");
    frames=0;stamp=current;
   }
   int rate=send||(model&&show)?rates[selected(71)]:mic.h?15:4;
   next+=1./rate;if(next<now())next=now()+.001;
  }
  MsgWaitForMultipleObjects(0,nullptr,FALSE,DWORD(max(0.,ceil((next-now())*1000))),QS_ALLINPUT);
 }
 timeEndPeriod(1);mic.close();return 0;
 }catch(exception&e){if(smoke)ofstream("check.log")<<e.what();else MessageBoxA(nullptr,e.what(),"MadoLip",MB_ICONERROR);return 1;}
}











