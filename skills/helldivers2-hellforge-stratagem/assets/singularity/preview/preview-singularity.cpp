// Offline D3D11/WARP preview of the actual shipped pixel shader. Never attaches to the game.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <vector>

static void check(HRESULT result,const char* label) {
    if(FAILED(result)) {fprintf(stderr,"%s: %08lx\n",label,(unsigned long)result);exit(1);}
}
static std::vector<unsigned char> read(const char* path) {
    FILE* f=fopen(path,"rb");if(!f){perror(path);exit(1);}
    fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);
    std::vector<unsigned char> data(n);if(fread(data.data(),1,n,f)!=(size_t)n)exit(1);fclose(f);return data;
}
static float film(float x) {return fminf(1,fmaxf(0,(x*(2.51f*x+.03f))/(x*(2.43f*x+.59f)+.14f)));}
int main(int argc,char**argv) {
    if(argc<4){fprintf(stderr,"preview-singularity shader.dxbc background.rgba output.bmp [seconds] [dust.dxbc]\n");return 1;}
    const unsigned width=1280,height=720;
    auto bytes=read(argv[2]);if(bytes.size()!=width*height*4)return 1;
    std::vector<float> scene(width*height*4),depth(width*height,100.f);
    for(unsigned p=0;p<width*height;p++) {
        for(unsigned c=0;c<3;c++)scene[p*4+c]=powf(bytes[p*4+c]/255.f,2.2f);
        scene[p*4+3]=1;
    }
    ID3D11Device* device=nullptr;ID3D11DeviceContext* context=nullptr;
    check(D3D11CreateDevice(nullptr,D3D_DRIVER_TYPE_WARP,nullptr,0,nullptr,0,D3D11_SDK_VERSION,
        &device,nullptr,&context),"D3D11 device");
    auto texture=[&](DXGI_FORMAT format,unsigned bind,const void* data,unsigned pitch){
        D3D11_TEXTURE2D_DESC d={};d.Width=width;d.Height=height;d.MipLevels=d.ArraySize=1;
        d.Format=format;d.SampleDesc.Count=1;d.Usage=D3D11_USAGE_DEFAULT;d.BindFlags=bind;
        D3D11_SUBRESOURCE_DATA initial={data,pitch,0};ID3D11Texture2D* t=nullptr;
        check(device->CreateTexture2D(&d,data?&initial:nullptr,&t),"texture");return t;
    };
    auto background=texture(DXGI_FORMAT_R32G32B32A32_FLOAT,D3D11_BIND_SHADER_RESOURCE,scene.data(),width*16);
    auto distances=texture(DXGI_FORMAT_R32_FLOAT,D3D11_BIND_SHADER_RESOURCE,depth.data(),width*4);
    auto target=texture(DXGI_FORMAT_R32G32B32A32_FLOAT,D3D11_BIND_RENDER_TARGET,scene.data(),width*16);
    ID3D11ShaderResourceView* srvs[2]={};
    check(device->CreateShaderResourceView(background,nullptr,&srvs[0]),"scene SRV");
    check(device->CreateShaderResourceView(distances,nullptr,&srvs[1]),"depth SRV");
    ID3D11RenderTargetView* output=nullptr;
    check(device->CreateRenderTargetView(target,nullptr,&output),"RTV");
    context->OMSetRenderTargets(1,&output,nullptr);context->PSSetShaderResources(19,2,srvs);
    D3D11_SAMPLER_DESC sd={};sd.Filter=D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU=sd.AddressV=sd.AddressW=D3D11_TEXTURE_ADDRESS_CLAMP;sd.MaxLOD=D3D11_FLOAT32_MAX;
    ID3D11SamplerState* samplers[2]={};check(device->CreateSamplerState(&sd,&samplers[0]),"sampler");
    sd.Filter=D3D11_FILTER_MIN_MAG_MIP_POINT;check(device->CreateSamplerState(&sd,&samplers[1]),"point sampler");
    context->PSSetSamplers(2,2,samplers);
    float constants[51][4]={};constants[2][1]=-10;
    constants[11][0]=constants[12][1]=constants[13][2]=1;
    constants[43][3]=argc>4?(float)atof(argv[4]):2.0f;
    constants[44][2]=width;constants[44][3]=height;
    D3D11_BUFFER_DESC bd={};bd.ByteWidth=sizeof(constants);bd.Usage=D3D11_USAGE_IMMUTABLE;bd.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
    D3D11_SUBRESOURCE_DATA init={constants,0,0};ID3D11Buffer* cb=nullptr;
    check(device->CreateBuffer(&bd,&init,&cb),"constants");context->PSSetConstantBuffers(0,1,&cb);
    const char* vs=R"(
struct V {float4 pos:SV_POSITION;float3 t0:TEXCOORD0;float3 t1:TEXCOORD1;float3 t2:TEXCOORD2;
float3 world:TEXCOORD3;float4 t4:TEXCOORD4;float2 uv:TEXCOORD5;};
V main(uint id:SV_VertexID){
float2 q[6]={float2(-1,-1),float2(1,1),float2(1,-1),float2(-1,-1),float2(-1,1),float2(1,1)};
float2 p=q[id];V o;o.pos=float4(p.x*.78*720.0/1280.0,p.y*.78-.12,.5,1);
o.t0=float3(1,0,0);o.t1=float3(0,1,0);o.t2=float3(0,0,1);o.world=float3(p.x*3.35,0,p.y*3.35);
o.t4=0;o.uv=float2(p.x*.5+.5,.5-p.y*.5);return o;})";
    ID3DBlob *compiled=nullptr,*errors=nullptr;
    HRESULT hr=D3DCompile(vs,strlen(vs),nullptr,nullptr,nullptr,"main","vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&compiled,&errors);
    if(errors)fwrite(errors->GetBufferPointer(),1,errors->GetBufferSize(),stderr);check(hr,"vertex compile");
    ID3D11VertexShader* vertex=nullptr;check(device->CreateVertexShader(compiled->GetBufferPointer(),compiled->GetBufferSize(),nullptr,&vertex),"VS");
    auto ps=read(argv[1]);ID3D11PixelShader* pixel=nullptr;
    check(device->CreatePixelShader(ps.data(),ps.size(),nullptr,&pixel),"PS");
    context->VSSetShader(vertex,nullptr,0);context->PSSetShader(pixel,nullptr,0);
    D3D11_RASTERIZER_DESC rd={};rd.FillMode=D3D11_FILL_SOLID;rd.CullMode=D3D11_CULL_NONE;rd.DepthClipEnable=TRUE;
    ID3D11RasterizerState* raster=nullptr;check(device->CreateRasterizerState(&rd,&raster),"raster");context->RSSetState(raster);
    D3D11_VIEWPORT vp={0,0,(float)width,(float)height,0,1};context->RSSetViewports(1,&vp);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);context->Draw(6,0);
    if(argc>5) {
        const char* transparent=R"(
struct V {float4 pos:SV_POSITION;float4 obj:TEXCOORD0;float4 t1:TEXCOORD1;float3 t2:TEXCOORD2;
float3 t3:TEXCOORD3;float3 nrm:TEXCOORD4;float3 world:TEXCOORD5;float3 view:TEXCOORD6;float2 uv:TEXCOORD7;};
V main(uint id:SV_VertexID){
float2 q[6]={float2(-1,-1),float2(1,1),float2(1,-1),float2(-1,-1),float2(-1,1),float2(1,1)};
float2 p=q[id];V o;o.pos=float4(p.x*.78*720.0/1280.0,p.y*.78-.12,.5,1);
o.obj=float4(p.x*3.35,0,p.y*3.35,1);o.t1=0;o.t2=0;o.t3=0;o.nrm=float3(0,-1,0);
o.world=o.obj.xyz;o.view=float3(0,-10,0)-o.world;o.uv=float2(p.x*.5+.5,.5-p.y*.5);return o;})";
        ID3DBlob* blob=nullptr;
        check(D3DCompile(transparent,strlen(transparent),nullptr,nullptr,nullptr,"main","vs_5_0",D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&blob,nullptr),"transparent VS compile");
        ID3D11VertexShader* dustVertex=nullptr;
        check(device->CreateVertexShader(blob->GetBufferPointer(),blob->GetBufferSize(),nullptr,&dustVertex),"transparent VS");
        auto dustCode=read(argv[5]);ID3D11PixelShader* dust=nullptr;
        check(device->CreatePixelShader(dustCode.data(),dustCode.size(),nullptr,&dust),"dust PS");
        D3D11_BLEND_DESC blend={};auto& rt=blend.RenderTarget[0];rt.BlendEnable=TRUE;
        rt.SrcBlend=D3D11_BLEND_SRC_ALPHA;rt.DestBlend=D3D11_BLEND_ONE;rt.BlendOp=D3D11_BLEND_OP_ADD;
        rt.SrcBlendAlpha=D3D11_BLEND_ONE;rt.DestBlendAlpha=D3D11_BLEND_ZERO;rt.BlendOpAlpha=D3D11_BLEND_OP_ADD;
        rt.RenderTargetWriteMask=D3D11_COLOR_WRITE_ENABLE_ALL;
        ID3D11BlendState* additive=nullptr;check(device->CreateBlendState(&blend,&additive),"transparent blend");
        context->OMSetBlendState(additive,nullptr,0xffffffff);
        context->VSSetShader(dustVertex,nullptr,0);context->PSSetShader(dust,nullptr,0);context->Draw(6,0);
    }
    D3D11_TEXTURE2D_DESC td={};target->GetDesc(&td);td.Usage=D3D11_USAGE_STAGING;td.BindFlags=0;td.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    ID3D11Texture2D* staging=nullptr;check(device->CreateTexture2D(&td,nullptr,&staging),"staging");context->CopyResource(staging,target);
    D3D11_MAPPED_SUBRESOURCE mapped={};check(context->Map(staging,0,D3D11_MAP_READ,0,&mapped),"readback");
    std::vector<unsigned char> bmp(width*height*4);
    for(unsigned y=0;y<height;y++)for(unsigned x=0;x<width;x++)for(unsigned c=0;c<3;c++) {
        float value=((float*)((char*)mapped.pData+y*mapped.RowPitch))[x*4+c];
        if(!isfinite(value)){fprintf(stderr,"Nonfinite shader output\n");return 1;}
        bmp[(y*width+x)*4+2-c]=(unsigned char)(powf(film(value),1.f/2.2f)*255+.5f);
    }
    context->Unmap(staging,0);
    FILE* file=fopen(argv[3],"wb");if(!file)return 1;
    BITMAPFILEHEADER head={};head.bfType=0x4D42;head.bfOffBits=sizeof(head)+sizeof(BITMAPINFOHEADER);head.bfSize=head.bfOffBits+(DWORD)bmp.size();
    BITMAPINFOHEADER info={};info.biSize=sizeof(info);info.biWidth=width;info.biHeight=-(LONG)height;info.biPlanes=1;info.biBitCount=32;
    fwrite(&head,sizeof(head),1,file);fwrite(&info,sizeof(info),1,file);fwrite(bmp.data(),1,bmp.size(),file);fclose(file);
    printf("Actual DXBC shader rendered via D3D11 WARP: %s\n",argv[3]);
    return 0;
}
