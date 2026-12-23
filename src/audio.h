struct Voice {
 float samples[480]{}, mouth[5]{}, level=0;
 void feed(short* x,int gain){
  memmove(samples,samples+160,320*sizeof(float));
  double energy=0;
  for(int i=0;i<160;i++){
   float v=x[i]/32768.f;
   samples[320+i]=v; energy+=v*v;
  }
  level=float(sqrt(energy/160)*pow(10.,(gain-50)/40.));
  float amt=std::clamp((level-.009f)*15,0.f,1.f);
  double scores[5]{},total=0;
  if(amt>0){
   // Pre-emphasized 30 ms window, LPC envelope sampled every 50 Hz.
   double w[480]{},r[17]{},a[17]{1};
   for(int i=1;i<480;i++)w[i]=(samples[i]-.96*samples[i-1])*(.54-.46*cos(i*.013117));
   for(int k=0;k<=16;k++)for(int i=k;i<480;i++)r[k]+=w[i]*w[i-k];
   double err=r[0]*1.001+1e-10;
   for(int k=1;k<=16;k++){
    double z=r[k],old[17]; memcpy(old,a,sizeof a);
    for(int j=1;j<k;j++)z+=a[j]*r[k-j];
    a[k]=std::clamp(-z/err,-.999,.999);
    for(int j=1;j<k;j++)a[j]+=a[k]*old[k-j];
    err*=1-a[k]*a[k];
   }
   double p[64]{};
   for(int k=4;k<64;k++){
    double re=1,im=0,c=cos(k*.019634954),s=sin(k*.019634954),u=1,v=0;
    for(int j=1;j<=16;j++){double t=u*c-v*s;v=u*s+v*c;u=t;re+=a[j]*u;im+=a[j]*v;}
    p[k]=1/(re*re+im*im+1e-12);
   }
   auto peak=[&](int l,int h){int b=l;for(int i=l+1;i<=h;i++)if(p[i]>p[b])b=i;return b;};
   int f1=peak(5,19),f2=peak(std::max(15,f1+5),60);
   const int proto[][2]={{16,27},{6,48},{7,29},{11,40},{10,19}};
   for(int i=0;i<5;i++){
    double d=(f1-proto[i][0])/3.,e=(f2-proto[i][1])/5.;
    total+=scores[i]=exp(-.7*(d*d+e*e));
   }
  }
  for(int i=0;i<5;i++)mouth[i]+=(amt*float(scores[i]/(total+1e-30))-mouth[i])*(amt>0?.28f:.15f);
 }
};
struct Mic:Voice {
 HWAVEIN h=nullptr;
 WAVEHDR hdr[12]{}; short data[12][160]{}; int next=0;
 void close(){
  if(h){waveInReset(h);for(auto &b:hdr)waveInUnprepareHeader(h,&b,sizeof b);waveInClose(h);h=nullptr;}
  next=0;static_cast<Voice&>(*this)=Voice{};
 }
 ~Mic(){close();}
 bool start(int index){
  close();if(index==0)return true;
  WAVEFORMATEX f={WAVE_FORMAT_PCM,1,16000,32000,2,16,0};
  if(waveInOpen(&h,index-2,&f,0,0,CALLBACK_NULL))return false;
  for(int i=0;i<12;i++){
   auto &b=hdr[i];b={};b.lpData=(char*)data[i];b.dwBufferLength=320;
   if(waveInPrepareHeader(h,&b,sizeof b)||waveInAddBuffer(h,&b,sizeof b)){close();return false;}
  }
  if(waveInStart(h)){close();return false;}return true;
 }
 void poll(int gain){
  for(int i=0;h&&i<12;i++){
   auto &b=hdr[next];if(!(b.dwFlags&WHDR_DONE))break;
   if(b.dwBytesRecorded==320)feed(data[next],gain);
   if(waveInAddBuffer(h,&b,sizeof b)){close();break;}
   next=(next+1)%12;
  }
 }
};
