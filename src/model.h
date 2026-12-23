
struct Pose {float x=0,y=0,yaw=0,pitch=0,zoom=1;};
struct Bind {int id,index;float wt;};
struct Face {string name;vector<Bind> binds;bool block=false,eyes=false;};
struct Node {Mat base,world;int parent=-1,hair=0;};
struct Delta {UINT i;XMFLOAT3 v;};
struct Part {
 int node,mesh;Buf vb,ib;UINT count;Tex tex,shadeTex;XMFLOAT3 ink{.13f,.10f,.16f};float width=0;bool screenWidth=false;XMFLOAT4 shade{1,1,1,-1};float shift=0;XMFLOAT4 color;float cut;
 vector<Vertex> base,tmp;vector<vector<Delta>> deltas;vector<float> weights,last;
 vector<pair<int,Mat>> joints;
};
struct Model{
 vector<Node> nodes;vector<int> order;vector<Part> parts;
 int basic[5]={-1,-1,-1,-1,-1};vector<Face> faces;int slots[6]={-1,-1,-1,-1,-1,-1};
 int head=-1,spine=-1,armL=-1,armR=-1;
 bool hairOn=true;int hairCount=0,toonCount=0,inkCount=0;bool old=false;float height=1.7f,center=.85f;
 static bool surpriseName(string s){
  string key;
  for(unsigned char c:s){
   if(c==' '||c=='_'||c=='-'||c=='.')continue;
   key+=char(c>='A'&&c<='Z'?c+32:c);
  }
  return key=="surprised"||key=="surprise"||key=="fclallsurprised"||
         key=="驚き"||key=="驚く"||key=="びっくり"||key=="ビックリ"||key=="おどろき";
 }
 void load(Renderer&r,const wstring&path){
  ifstream f(filesystem::path(path),ios::binary|ios::ate);auto len=f.tellg();
  if(len<24||len>512*1024*1024)throw runtime_error("VRM file / size");
  vector<char> bytes((size_t)len);f.seekg(0);if(!f.read(bytes.data(),len))throw runtime_error("read");
  cgltf_options opt{};cgltf_data*d=nullptr;
  if(cgltf_parse(&opt,bytes.data(),bytes.size(),&d))throw runtime_error("GLB");
  unique_ptr<cgltf_data,decltype(&cgltf_free)> guard(d,cgltf_free);
  if(!d->bin||d->buffers_count!=1||d->buffers[0].uri||cgltf_load_buffers(&opt,d,nullptr)||cgltf_validate(d))throw runtime_error("invalid glTF");
  J ext;
  for(size_t i=0;i<d->data_extensions_count;i++){
   auto &e=d->data_extensions[i];if(string(e.name)=="VRM"||string(e.name)=="VRMC_vrm"){old=string(e.name)=="VRM";ext=J::parse(e.data);break;}
  }
  if(ext.is_null())throw runtime_error("VRM extension");
  map<string,int>bones;
  if(old){for(auto&b:ext["humanoid"]["humanBones"])bones[b.at("bone").get<string>()]=b.at("node");}
  else for(auto&[s,b]:ext["humanoid"]["humanBones"].items())bones[s]=b.at("node");
  auto bone=[&](string k){return bones.count(k)?bones[k]:-1;};
  head=bone("head");spine=bone("spine");armL=bone("leftUpperArm");armR=bone("rightUpperArm");
  int customSurprise=-1;
  auto face=[&](string name,string preset,J&obj){
   Face a;a.name=name;a.block=obj.value("overrideMouth","none")=="block";a.eyes=obj.value("overrideBlink","none")=="block";
   if(obj.value("overrideMouth","none")=="blend")a.block=true;
   for(auto&b:obj[old?"binds":"morphTargetBinds"])a.binds.push_back({b.value(old?"mesh":"node",-1),b.value("index",-1),b.value("weight",old?100.f:1.f)/(old?100.f:1.f)});
   const char* keys[]={"a","i","u","e","o","blink","aa","ih","ou","ee","oh","blink"};
   for(int i=0;i<6;i++)if(preset==keys[i+(old?0:6)])slots[i]=int(faces.size());
   
   const char* emotions[]={"joy","angry","sorrow","fun","surprised","happy","angry","sad","relaxed","surprised"};
   for(int b=0;b<5;b++)if(preset==emotions[b+(old?0:5)])basic[b]=int(faces.size());
   if(customSurprise<0&&(preset=="unknown"||preset.empty())&&surpriseName(name)){
    for(auto&bind:a.binds)if(bind.id>=0&&bind.index>=0&&bind.wt>0){customSurprise=int(faces.size());break;}
   }
   faces.push_back(a);
  };
  if(old){for(auto&b:ext["blendShapeMaster"]["blendShapeGroups"]){string p=b.value("presetName","unknown");face(b.value("name",p),p,b);}}
  else for(auto g:{"preset","custom"})for(auto&[name,b]:ext["expressions"][g].items())face(name,string(g)=="preset"?name:"",b);
  if(customSurprise>=0&&(basic[4]<0||faces[basic[4]].binds.empty()))basic[4]=customSurprise;
  nodes.resize(d->nodes_count);
  for(int i=0;i<int(nodes.size());i++){
   auto&n=d->nodes[i];auto &u=nodes[i];XMFLOAT4X4 m;cgltf_node_transform_local(&n,&m._11);u.base=XMLoadFloat4x4(&m);
   if(n.parent)u.parent=int(n.parent-d->nodes);else order.push_back(i);
  }
  for(size_t k=0;k<order.size();k++){
   if(order.size()>nodes.size())throw runtime_error("tree");
   auto&n=d->nodes[order[k]];for(size_t j=0;j<n.children_count;j++)order.push_back(int(n.children[j]-d->nodes));
  }
  if(order.size()!=nodes.size())throw runtime_error("hierarchy");
  // Only named hair chains registered by the author. No collision simulation.
  auto hairName=[](string s){
   for(auto&c:s)if(c>='A'&&c<='Z')c+=32;
   return s.find("hair")!=string::npos||s.find("髪")!=string::npos||s.find("ヘア")!=string::npos||s.find("bangs")!=string::npos;
  };
  vector<int> spring(nodes.size(),0);
  if(old){
   for(auto&group:ext["secondaryAnimation"]["boneGroups"]){
    bool named=group.contains("comment")&&group["comment"].is_string()&&hairName(group["comment"].get<string>());
    for(auto&b:group["bones"]){int idx=b.get<int>();if(unsigned(idx)<nodes.size())spring[idx]=named?2:1;}
   }
  }else for(size_t e=0;e<d->data_extensions_count;e++){
   auto&entry=d->data_extensions[e];if(string(entry.name)!="VRMC_springBone")continue;
   J data=J::parse(entry.data);
   for(auto&group:data["springs"]){
    bool named=hairName(group.value("name",""));
    for(auto&joint:group["joints"]){int idx=joint.value("node",-1);if(unsigned(idx)<nodes.size())spring[idx]=named?2:1;}
   }
  }
  for(int idx:order){
   auto&n=nodes[idx];int par=n.parent;
   if(old&&par>=0&&!spring[idx])spring[idx]=spring[par];
   if(!spring[idx]||idx==head||idx==spine)continue;
   int depth=par>=0?nodes[par].hair:0;
   if(depth||spring[idx]==2||hairName(d->nodes[idx].name?d->nodes[idx].name:"")){
    n.hair=depth+1;hairCount++;
   }
  }
  animate(0,0);
  map<cgltf_image*,Tex> images;
  float lo=FLT_MAX,hi=-FLT_MAX;
  for(int id:order){
   auto&n=d->nodes[id];if(!n.mesh)continue;
   for(size_t k=0;k<n.mesh->primitives_count;k++){
    auto&p=n.mesh->primitives[k];if(p.type!=cgltf_primitive_type_triangles)continue;
    Part q{};q.node=id;q.mesh=int(n.mesh-d->meshes);q.tex=r.white;q.color={1,1,1,1};
    if(auto m=p.material){
     auto &base=m->pbr_metallic_roughness;auto col=base.base_color_factor;
     q.color={powf(col[0],.4545f),powf(col[1],.4545f),powf(col[2],.4545f),col[3]};
     q.cut=m->alpha_mode==cgltf_alpha_mode_blend?-1:m->alpha_mode==cgltf_alpha_mode_mask?m->alpha_cutoff:0;
     if(auto tex=base.base_color_texture.texture)if(auto im=tex->image){
      if(!images.count(im))images[im]=r.decode(im->buffer_view);
      q.tex=images[im];
     }
    }
    q.shadeTex=q.tex;
    auto normal=cgltf_find_accessor(&p,cgltf_attribute_type_normal,0);
    if(auto mat=p.material;mat&&normal){
     J toon;int idx=int(mat-d->materials);
     if(old){
      auto&props=ext["materialProperties"];
      if(props.is_array()&&idx<int(props.size())&&props[idx].is_object()&&props[idx].value("shader","")=="VRM/MToon")toon=props[idx];
     }else for(size_t e=0;e<mat->extensions_count;e++){
      auto&entry=mat->extensions[e];if(string(entry.name)=="VRMC_materials_mtoon")toon=J::parse(entry.data);
     }
     if(toon.is_object()){
      // VRM0 stores outline width in centimetres, VRM1 in metres or viewport units.
      J inkColor;
      if(old){
       auto&fp=toon["floatProperties"];
       if(fp.is_object()){
        int mode=int(fp.value("_OutlineWidthMode",0.f));
        q.screenWidth=mode==2;
        if(mode==1||mode==2)q.width=fp.value("_OutlineWidth",0.f)*.01f;
       }
       inkColor=toon["vectorProperties"]["_OutlineColor"];
      }else{
       string mode=toon.value("outlineWidthMode","none");
       q.screenWidth=mode=="screenCoordinates";
       if(q.screenWidth||mode=="worldCoordinates")q.width=toon.value("outlineWidthFactor",0.f);
       inkColor=toon["outlineColorFactor"];
      }
      if(inkColor.is_array()&&inkColor.size()>=3){
       auto chan=[&](int i){float v=clamp(inkColor.at(i).get<float>(),0.f,1.f);return old?v:powf(v,.454545f);};
       q.ink={chan(0),chan(1),chan(2)};
      }
      if(q.width>0)inkCount++;
      toonCount++;
      J shade=old?toon["vectorProperties"]["_ShadeColor"]:toon["shadeColorFactor"];
      auto component=[&](int i){
       float x=shade.is_array()&&shade.size()>i?shade.at(i).get<float>():1.f;
       return old?x:powf(max(0.f,x),.454545f);
      };
      int tex=-1;float amount=.9f;
      if(old){
       auto&fp=toon["floatProperties"];
       if(fp.is_object()){
        float shift=clamp(fp.value("_ShadeShift",0.f),-1.f,1.f);
        float upper=1+(shift-1)*fp.value("_ShadeToony",.9f);
        amount=1-(upper-shift)*.5f;q.shift=-(upper+shift)*.5f;
       }
       if(toon["textureProperties"].is_object())tex=toon["textureProperties"].value("_ShadeTexture",-1);
      }else{
       q.shift=toon.value("shadingShiftFactor",0.f);amount=toon.value("shadingToonyFactor",.9f);
       if(toon["shadeMultiplyTexture"].is_object())tex=toon["shadeMultiplyTexture"].value("index",-1);
      }
      q.shade={component(0),component(1),component(2),clamp(amount,0.f,1.f)};
      if(unsigned(tex)<d->textures_count)if(auto im=d->textures[tex].image){
       if(!images.count(im))images[im]=r.decode(im->buffer_view);
       q.shadeTex=images[im];
      }
     }
    }
    auto pos=cgltf_find_accessor(&p,cgltf_attribute_type_position,0),uv=cgltf_find_accessor(&p,cgltf_attribute_type_texcoord,0),joint=cgltf_find_accessor(&p,cgltf_attribute_type_joints,0),weight=cgltf_find_accessor(&p,cgltf_attribute_type_weights,0);
    if(!pos||pos->count>5000000)throw runtime_error("vertices");
    if(n.skin&&joint&&weight){
     if(n.skin->joints_count>512)throw runtime_error("skin > 512");
     for(size_t j=0;j<n.skin->joints_count;j++){
      Mat ib=XMMatrixIdentity();if(auto a=n.skin->inverse_bind_matrices){XMFLOAT4X4 v;if(!cgltf_accessor_read_float(a,j,&v._11,16))throw runtime_error("bind matrix");ib=XMLoadFloat4x4(&v);}
      q.joints.emplace_back(int(n.skin->joints[j]-d->nodes),ib);
     }
    }
    vector<Vertex> vertices(pos->count);
    for(size_t i=0;i<pos->count;i++){
     auto&v=vertices[i];if(normal)cgltf_accessor_read_float(normal,i,&v.normal.x,3);cgltf_accessor_read_float(pos,i,&v.p.x,3);if(uv)cgltf_accessor_read_float(uv,i,&v.uv.x,2);
     Mat world=nodes[id].world;
     if(!q.joints.empty()){
      cgltf_accessor_read_uint(joint,i,v.j,4);cgltf_accessor_read_float(weight,i,v.w,4);
      int b=int(max_element(v.w,v.w+4)-v.w);auto&z=q.joints.at(v.j[b]);world=z.second*nodes[z.first].world;
     }
     float y=XMVectorGetY(XMVector3TransformCoord(XMLoadFloat3(&v.p),world));lo=min(lo,y);hi=max(hi,y);
    }
    vector<UINT> idx(p.indices?p.indices->count:pos->count);
    for(size_t i=0;i<idx.size();i++)idx[i]=UINT(p.indices?cgltf_accessor_read_index(p.indices,i):i);
    q.count=UINT(idx.size());q.ib=r.buffer(q.count*4,D3D11_BIND_INDEX_BUFFER,idx.data());
    q.vb=r.buffer(UINT(vertices.size()*sizeof(Vertex)),D3D11_BIND_VERTEX_BUFFER,vertices.data(),p.targets_count>0);
    if(p.targets_count){
     q.base=move(vertices);q.deltas.resize(p.targets_count);q.weights.resize(p.targets_count);q.last=q.weights;
     vector<float> delta(pos->count*3);
     for(size_t j=0;j<p.targets_count;j++){
      auto&t=p.targets[j];for(size_t l=0;l<t.attributes_count;l++)if(t.attributes[l].type==cgltf_attribute_type_position){
       if(cgltf_accessor_unpack_floats(t.attributes[l].data,delta.data(),delta.size())!=delta.size())throw runtime_error("morph");
       for(UINT i=0;i<pos->count;i++){float*a=&delta[3*i];if(a[0]||a[1]||a[2])q.deltas[j].push_back({i,{a[0],a[1],a[2]}});}
      }
     }
    }
    parts.push_back(move(q));
   }
  }
  if(parts.empty()||hi<=lo)throw runtime_error("mesh");
  height=(hi-lo)*1.06f;center=(hi+lo)/2;
  stable_sort(parts.begin(),parts.end(),[](const Part&a,const Part&b){return a.cut>b.cut;});
 }
 void animate(float t,float strength){
  for(int i:order){
   auto&n=nodes[i];Mat m=n.base;
   if(i==head)m=XMMatrixRotationRollPitchYaw(.025f*sin(t*1.1f)*strength,.044f*sin(t*.87f)*strength,.023f*cos(t*.75f)*strength)*m;
   if(i==spine)m=XMMatrixRotationZ(.012f*sin(t*.93f)*strength)*XMMatrixScaling(1,1+.009f*sin(t*1.9f)*strength,1)*m;

   if(hairOn&&strength>0&&n.hair>0&&n.hair<=8){
    float delay=.18f+.075f*n.hair,amp=strength/(1+.38f*(n.hair-1));
    float roll=-.021f*sin((t-delay)*.93f)-.009f*cos((t-delay)*.75f);
    m=XMMatrixRotationRollPitchYaw(-.009f*sin((t-delay)*1.1f)*amp,0,roll*amp)*m;
   }
   n.world=n.parent<0?m:m*nodes[n.parent].world;
   if(i==armL||i==armR){
    auto p=n.world.r[3];n.world=n.world*XMMatrixTranslationFromVector(XMVectorNegate(p))*XMMatrixRotationZ(XMVectorGetX(p)>0?-1.16f:1.16f)*XMMatrixTranslationFromVector(p);
   }
  }
 }
 void draw(Renderer&r,Pose a,float t,float motion,float blink,int face,float*mouth){
  animate(t,motion);float h=height/a.zoom,w=h*r.W/r.H;

  auto rot=XMMatrixRotationRollPitchYaw(a.pitch,a.yaw+(old?XM_PI:0),0);
  auto sun=XMVector3Normalize(XMLoadFloat3(&r.sunDir));
  XMStoreFloat4(&r.k.light,XMVector3TransformNormal(sun,XMMatrixTranspose(rot)));
  r.k.vp=XMMatrixTranslation(0,-center,0)*XMMatrixRotationRollPitchYaw(a.pitch,a.yaw+(old?XM_PI:0),0)*XMMatrixTranslation(a.x*w,a.y*h,-10)*XMMatrixOrthographicRH(w,h,.01f,100);
  float volume=0;for(int i=0;i<5;i++)volume+=mouth[i];
  for(auto&q:parts){
   if(!q.base.empty()){
    fill(q.weights.begin(),q.weights.end(),0.f);
    auto add=[&](int id,float weight){
     if(id<0||weight<=0)return;
     for(auto b:faces.at(id).binds)if(b.id==(old?q.mesh:q.node)&&unsigned(b.index)<q.weights.size()){
      auto&v=q.weights[b.index];v=max(v,min(1.f,weight*b.wt));
     }
    };
    bool block=face>=0&&faces.at(face).block,eyes=face>=0&&faces.at(face).eyes;
    add(face,block?1:1-.45f*volume);if(!eyes)add(slots[5],blink);
    if(!block)for(int i=0;i<5;i++)add(slots[i],mouth[i]);
    if(q.weights!=q.last){
     q.tmp=q.base;for(size_t j=0;j<q.weights.size();j++)if(float b=q.weights[j])for(auto&d:q.deltas[j]){
      auto&v=q.tmp[d.i].p;v.x+=d.v.x*b;v.y+=d.v.y*b;v.z+=d.v.z*b;
     }
     r.update(q.vb.Get(),q.tmp.data(),q.tmp.size()*sizeof(Vertex));q.last=q.weights;
    }
   }
   r.k.shade=q.shade;r.k.light.w=q.shift;r.k.color=q.color;r.k.opt={q.cut,r.W*.5f,r.H*.5f,r.circle?min(r.W,r.H)*.5f:0.f};r.k.bones[0]=nodes[q.node].world;
   for(size_t i=0;i<q.joints.size();i++){auto&j=q.joints[i];r.k.bones[i]=j.second*nodes[j.first].world;}
   r.update(r.cb.Get(),&r.k,144+64*max(size_t(1),q.joints.size()));
   auto c=r.c.Get();c->OMSetBlendState(q.cut<0?r.blend.Get():nullptr,nullptr,~0u);c->OMSetDepthStencilState(q.cut<0?r.noWrite.Get():nullptr,0);
   UINT stride=sizeof(Vertex),zero=0;c->IASetVertexBuffers(0,1,q.vb.GetAddressOf(),&stride,&zero);c->IASetIndexBuffer(q.ib.Get(),DXGI_FORMAT_R32_UINT,0);
   c->PSSetShaderResources(0,1,q.tex.GetAddressOf());c->PSSetShaderResources(1,1,q.shadeTex.GetAddressOf());c->DrawIndexed(q.count,0,0);
   if(r.outline&&q.shade.w>=0&&(q.width>0||inkCount==0)){
    float pixels=q.width>0?q.width*r.H*(q.screenWidth?1.f:1.f/h):max(1.f,r.H/720.f);
    r.k.lighting.z=clamp(pixels,.5f,12.f)*h/r.H;
    r.k.shade={q.ink.x,q.ink.y,q.ink.z,0};
    r.update(r.cb.Get(),&r.k,144+64*max(size_t(1),q.joints.size()));
    c->RSSetState(r.inkRS.Get());c->DrawIndexed(q.count,0,0);c->RSSetState(r.rs.Get());
    r.k.lighting.z=0;
   }
  }
 }
};






