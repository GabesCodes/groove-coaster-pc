/**
 * @file
 * What D3DX and the engine did for the drawing code: reading pictures and making textures.
 *
 * Included inside an unnamed namespace by `flow/screen.cpp`. There must be `gpu`, the device. It also needs GDI+, `ComPtr`
 * and `library::Block`.
 */
/**
 * Throws `std::runtime_error` if a call has failed.
 * @param result  What the call returned.
 * @param what    Text of the exception.
 */
void need(HRESULT result,const char* what){if(FAILED(result))throw std::runtime_error(what);}

/** A picture in memory. */
struct Image {
    unsigned width=0,              ///< Width in pixels.
        height=0;                  ///< Height in pixels.
    std::vector<std::uint32_t> pixels; ///< The pixels, row by row from the top. ARGB, not multiplied with alpha.
};
/**
 * Reads an image file. Throws `std::runtime_error` if it cannot be read.
 * @param bytes  The file: a DDS with 32 bits a pixel and blue first, up to 4096x4096, or anything that GDI+ reads.
 * @return The picture.
 */
Image decode(Block bytes){
    Image out;
    auto le=[&](size_t at){std::uint32_t v;std::memcpy(&v,bytes.data()+at,4);return v;};
    if(bytes.size()>128&&!std::memcmp(bytes.data(),"DDS ",4)){
        out.height=le(12);out.width=le(16);
        if(!out.width||!out.height||out.width>4096||out.height>4096||le(88)!=32||le(92)!=0xff0000||
           bytes.size()<128+size_t(out.width)*out.height*4)throw std::runtime_error("Unsupported DDS image");
        out.pixels.resize(size_t(out.width)*out.height);
        std::memcpy(out.pixels.data(),bytes.data()+128,out.pixels.size()*4);
        return out;
    }
    ComPtr<IStream> stream;
    LARGE_INTEGER zero{};
    need(CreateStreamOnHGlobal(nullptr,TRUE,&stream),"Image stream");
    need(stream->Write(bytes.data(),ULONG(bytes.size()),nullptr),"Image stream");
    need(stream->Seek(zero,STREAM_SEEK_SET,nullptr),"Image stream");
    Gdiplus::Bitmap bitmap(stream.Get(),FALSE);
    if(bitmap.GetLastStatus()!=Gdiplus::Ok)throw std::runtime_error("Unreadable image");
    out.width=bitmap.GetWidth();out.height=bitmap.GetHeight();
    out.pixels.resize(size_t(out.width)*out.height);
    Gdiplus::BitmapData data{};
    data.Stride=int(out.width*4);data.Scan0=out.pixels.data();data.Width=out.width;data.Height=out.height;
    data.PixelFormat=PixelFormat32bppARGB;
    Gdiplus::Rect all(0,0,int(out.width),int(out.height));
    if(bitmap.LockBits(&all,Gdiplus::ImageLockModeRead|Gdiplus::ImageLockModeUserInputBuf,PixelFormat32bppARGB,&data)!=Gdiplus::Ok)
        throw std::runtime_error("Unreadable image");
    bitmap.UnlockBits(&data);
    return out;
}
/**
 * Makes a texture. Throws `std::runtime_error` if that fails.
 * @param image   The picture.
 * @param levels  True makes all smaller levels too, each the average of the one before, as `0057B300` asks of D3DX for
 *                game art. Only if width and height are powers of two.
 * @return The texture, in managed memory.
 */
ComPtr<IDirect3DTexture9> upload(Image image,bool levels){
    ComPtr<IDirect3DTexture9> out;
    levels=levels&&std::has_single_bit(image.width)&&std::has_single_bit(image.height);
    need(gpu->CreateTexture(image.width,image.height,levels?0:1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&out,nullptr),"Texture");
    for(DWORD level=0;level<out->GetLevelCount();++level){
        if(level){
            Image next;
            next.width=std::max(1u,image.width/2);next.height=std::max(1u,image.height/2);
            next.pixels.resize(size_t(next.width)*next.height);
            for(unsigned y=0;y<next.height;++y)for(unsigned x=0;x<next.width;++x){
                std::uint32_t mixed=0;
                for(int shift=0;shift<32;shift+=8){
                    unsigned sum=2;
                    for(unsigned k=0;k<4;++k)
                        sum+=image.pixels[size_t(std::min(2*y+k/2,image.height-1))*image.width+std::min(2*x+k%2,image.width-1)]>>shift&255;
                    mixed|=(sum/4)<<shift;
                }
                next.pixels[size_t(y)*next.width+x]=mixed;
            }
            image=std::move(next);
        }
        D3DLOCKED_RECT to{};
        need(out->LockRect(level,&to,nullptr,0),"Texture");
        for(unsigned y=0;y<image.height;++y)
            std::memcpy(static_cast<BYTE*>(to.pBits)+size_t(to.Pitch)*y,image.pixels.data()+size_t(y)*image.width,image.width*4);
        out->UnlockRect(level);
    }
    return out;
}
/**
 * Makes a picture of a text, white on nothing. In place of the game's own bitmap font.
 * @param text  The text. Cut off after 1024 pixels.
 * @param size  Height of the letters in pixels.
 * @return The texture, empty for an empty text.
 */
ComPtr<IDirect3DTexture9> write(const std::wstring& text,float size){
    if(text.empty())return {};
    Gdiplus::Font face(L"Segoe UI",size,Gdiplus::FontStyleBold,Gdiplus::UnitPixel);
    Gdiplus::RectF box;
    {
        Gdiplus::Bitmap one(1,1,PixelFormat32bppARGB);
        Gdiplus::Graphics g(&one);
        g.MeasureString(text.c_str(),int(text.size()),&face,Gdiplus::PointF{},&box);
    }
    const int w=std::clamp(int(box.Width)+2,1,1024),h=std::clamp(int(box.Height)+1,1,128);
    Image image;
    image.width=unsigned(w);image.height=unsigned(h);image.pixels.resize(size_t(w)*h);
    {
        Gdiplus::Bitmap page(w,h,w*4,PixelFormat32bppARGB,reinterpret_cast<BYTE*>(image.pixels.data()));
        Gdiplus::Graphics g(&page);
        g.SetTextRenderingHint(Gdiplus::TextRenderingHintAntiAliasGridFit);
        Gdiplus::SolidBrush white(Gdiplus::Color(0xffffffffu));
        g.DrawString(text.c_str(),int(text.size()),&face,Gdiplus::PointF{},&white);
    }
    for(auto& p:image.pixels)p|=0xffffff;
    return upload(std::move(image),false);
}
