// macOS asset compiler. Run tools/fun-meter/bake.sh from a checkout.
// Draw ink and lettering at 4x, box-filter before converting to panel RGB565.
// No image decoder or font files are needed by the firmware.
#import <AppKit/AppKit.h>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>
using namespace std;

namespace {
constexpr int sizePx = 466, ss = 4, raster = sizePx * ss;
constexpr int scaleStart = 84, scaleWidth = 280;
struct Pixel { uint8_t r,g,b,a; };
vector<Pixel> bits(raster * raster);
CGContextRef ctx;
FILE* output;
uint32_t hashValue = 2166136261u;

void rect(float x, float y, float w, float h, int rgb, float opacity = 1) {
  CGContextSetRGBFillColor(ctx, (rgb >> 16) / 255., ((rgb >> 8) & 255) / 255.,
                          (rgb & 255) / 255., opacity);
  CGContextFillRect(ctx, CGRectMake(x, y, w, h));
}

// Align on visible bounds. Shadow and shine sit inside the bezel.
void text(NSString* str, NSString* family, float size, float tracking,
          float x, float y, int rgb, float alpha = 1) {
  NSFont* font = [NSFont fontWithName:family size:size];
  assert(font);
  auto color = [NSColor colorWithSRGBRed:(rgb >> 16) / 255.
                                   green:((rgb >> 8) & 255) / 255.
                                    blue:(rgb & 255) / 255. alpha:alpha];
  auto line = [[NSAttributedString alloc] initWithString:str attributes:@{
     NSFontAttributeName:font, NSForegroundColorAttributeName:color, NSKernAttributeName:@(tracking)}];
  CTLineRef run = CTLineCreateWithAttributedString((__bridge CFAttributedStringRef)line);
  auto bounds = CTLineGetBoundsWithOptions(run, kCTLineBoundsUseGlyphPathBounds);
  CGContextSaveGState(ctx);
  CGContextTranslateCTM(ctx, x, y);
  CGContextScaleCTM(ctx, 1, -1);
  CGContextSetTextMatrix(ctx, CGAffineTransformIdentity);
  CGContextSetTextPosition(ctx, -CGRectGetMidX(bounds), -CGRectGetMidY(bounds));
  CTLineDraw(run, ctx);
  CGContextRestoreGState(ctx);
  CFRelease(run);
}

void scale() {
  // Slightly translucent inks let the texture and warm light show through.
  constexpr float length = scaleWidth;
  rect(scaleStart, 220, length * .60f, 18, 0x00623a, .955f);
  rect(scaleStart + length * .60f, 220, length * .20f, 18, 0xea9e00, .97f);
  rect(scaleStart + length * .80f, 220, length * .20f, 18, 0xb32116, .96f);
  rect(scaleStart, 237.6f, length, .7f, 0x24180f, .86f);
  for (int i = 0; i <= 20; ++i) {
    const int x = scaleStart + i * scaleWidth / 20;
    const int top = i % 4 == 0 ? 193 : i % 2 == 0 ? 206 : 212;
    const float w = i % 4 == 0 ? 3.0f : 1.35f;
    rect(x - w/2, top, w, 238 - top, 0x140e09, .97f);
    if (i % 4 == 0) {
      text([NSString stringWithFormat:@"%d", i*5], @"HelveticaNeue-Medium", 23, .35f,
           x, 175.5f, 0x191209, .99f);
    }
  }
  text(@"%", @"HelveticaNeue-Medium", 19.5f, 0, 385, 228, 0x191209);
}

// The illuminated jewel has two reflections on the curved surface, an
// amber body, a hot center and a little bounce light on the metal ring.
void illuminate(float cx, float cy) {
  for (int j = (cy-21)*ss; j < (cy+21)*ss; ++j) {
    for (int i = (cx-21)*ss; i < (cx+21)*ss; ++i) {
      Pixel& p = bits[j*raster+i];
      const float x = (i+.5f)/ss-cx, y = (j+.5f)/ss-cy;
      const float r = hypotf(x,y);
      float halo = expf(-.5f * r*r / 100.f);
      float glint = expf(-.5f*((r-11.4f)*(r-11.4f))/.4f);
      float filament = expf(-.5f * (x*x+(y-3)*(y-3))/12.f);
      float glass = clamp((10.2f-r)*2, 0.f, 1.f);
      float light = .58f + .45f*filament + y*.014f;
      auto add = [](int a,float lift) {return uint8_t(min(255.f,a+lift));};
      p.r=add(p.r, 96*halo + 104*glint + 255*glass*light);
      p.g=add(p.g, 43*halo + 62*glint + glass*(60 + 156*filament + 2.5f*y));
      p.b=add(p.b, 6*halo + 8*glint + glass*(8 + 161*filament));
    }
  }
}

void writePatch(int x0, int y0, int w, int h) {
  for (int y=y0; y<y0+h; ++y) {
    for (int x=x0; x<x0+w; ++x) {
      int r=0,g=0,b=0;
      for (int j=0; j<ss; ++j) for (int i=0; i<ss; ++i) {
        Pixel p=bits[(y*ss+j)*raster + x*ss+i];
        r+=p.r; g+=p.g; b+=p.b;
      }
      // Round to the nearest available panel color. Store in M5Canvas byte order.
      constexpr int full = ss*ss*255;
      int c=((r*31+full/2)/full<<11) | ((g*63+full/2)/full<<5) | ((b*31+full/2)/full);
      fputc(c>>8,output);
      fputc(c&255,output);
      hashValue = (hashValue ^ c) * 16777619u;
    }
  }
}
}  // namespace

int main() {
  @autoreleasepool {
    auto url = [NSURL fileURLWithPath:@"tools/fun-meter/console.png"];
    auto src = CGImageSourceCreateWithURL((__bridge CFURLRef)url, nullptr);
    assert(src);
    auto image = CGImageSourceCreateImageAtIndex(src,0,nullptr);
    assert(image && CGImageGetWidth(image)==1254 && CGImageGetHeight(image)==1254);
    auto space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    ctx = CGBitmapContextCreate(bits.data(), raster,raster,8,raster*4,space,kCGImageAlphaPremultipliedLast);
    assert(ctx);
    CGContextSetInterpolationQuality(ctx,kCGInterpolationHigh);
    CGContextDrawImage(ctx,CGRectMake(0,0,raster,raster),image);
    CGContextTranslateCTM(ctx,0,raster);
    CGContextScaleCTM(ctx,ss,-ss);
    CGContextSetShouldSmoothFonts(ctx,false);
    CGContextSetShouldAntialias(ctx,true);
    scale();

    output=fopen("src/patterns/partypack/FunMeter.rgb565","wb");
    assert(output);
    writePatch(0,0,sizePx,sizePx);
    auto background=bits;
    for (int i=0; i<3; ++i) {
      bits=background;
      NSString* label = @[@"AVERAGE MAX", @"REAL TIME", @"RECORD PEAK"][i];
      text(label,@"HelveticaNeue-Bold",18,.85f,230,365,0x735035,.8f);
      text(label,@"HelveticaNeue-Bold",18,.85f,230,364,0xffdb94);
      writePatch(139,351,182,26);
    }
    bits=background;
    for (int x : {136,233,328}) {
      illuminate(x+.5f,68.6f);
      writePatch(x-21,47,43,43);
    }
    assert(!ferror(output));
    fclose(output);
    // PlatformIO will see a changed header even when only the artwork changes.
    FILE* header=fopen("src/patterns/partypack/FunMeterArt.h","w");
    assert(header);
    fprintf(header,"// Generated by tools/fun-meter/bake.sh. Artwork %08x.\n#pragma once\n"
                   "constexpr int kScaleLeft = %d;\nconstexpr int kScaleWidth = %d;\n",
                   hashValue,scaleStart,scaleWidth);
    fclose(header);
    CFRelease(src); CGImageRelease(image); CGColorSpaceRelease(space); CGContextRelease(ctx);
  }
}
