# Rebuild the runtime equirectangular asset; no Python packages required.
param([int]$Width = 0, [string]$OutputFile = 'milky_way.ppm')
$ErrorActionPreference = 'Stop'
if ($PSVersionTable.PSEdition -eq 'Core') {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $PSCommandPath -Width $Width -OutputFile $OutputFile
    if ($LASTEXITCODE -ne 0) { throw 'Sky preparation failed' }
    exit
}
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
public static class SkyAsset {
    public static void Convert(string source, string target, int width) {

        using (var image = Image.FromFile(source))
        using (var src = new Bitmap(image.Width,image.Height,PixelFormat.Format24bppRgb)) {
            using(var g=Graphics.FromImage(src)) g.DrawImageUnscaled(image,0,0);
            if(width==0)width=src.Width;
            if(width<16||width%2!=0||width>src.Width)throw new ArgumentException("Width must be even, >=16 and <=source width; 0 preserves native resolution");
            if(src.Width!=2*src.Height)throw new ArgumentException("Expected 2:1 source");
            var data=src.LockBits(new Rectangle(0,0,src.Width,src.Height),ImageLockMode.ReadOnly,PixelFormat.Format24bppRgb);
            try {
                var pixels=new byte[data.Stride*src.Height];Marshal.Copy(data.Scan0,pixels,0,pixels.Length);
                var linear=new double[256];for(int i=0;i<256;i++){double v=i/255.0;linear[i]=v<=.04045?v/12.92:Math.Pow((v+.055)/1.055,2.4);}
                double scale=src.Width/(double)width;
                using(var f=File.Create(target)) {
                    var header=System.Text.Encoding.ASCII.GetBytes("P6\n"+width+" "+width/2+"\n255\n");f.Write(header,0,header.Length);
                    if(width==src.Width) {
                        for(int y=0;y<src.Height;y++)for(int x=0;x<src.Width;x++)for(int k=0;k<3;k++)f.WriteByte(pixels[y*data.Stride+x*3+2-k]);
                        return;
                    }
                    for(int y=0;y<width/2;y++)for(int x=0;x<width;x++) {
                        double[] sum=new double[3];double total=0;
                        for(int sy=(int)(y*scale);sy<Math.Min(src.Height,Math.Ceiling((y+1)*scale));sy++) {
                            double wy=Math.Min((y+1)*scale,sy+1)-Math.Max(y*scale,sy);
                            for(int sx=(int)(x*scale);sx<Math.Min(src.Width,Math.Ceiling((x+1)*scale));sx++) {
                                double w=wy*(Math.Min((x+1)*scale,sx+1)-Math.Max(x*scale,sx));total+=w;
                                for(int k=0;k<3;k++)sum[k]+=w*linear[pixels[sy*data.Stride+sx*3+2-k]];
                            }
                        }
                        for(int k=0;k<3;k++){double v=sum[k]/total;double c=v<=.0031308?12.92*v:1.055*Math.Pow(v,1/2.4)-.055;f.WriteByte((byte)Math.Max(0,Math.Min(255,Math.Round(c*255))));}
                    }
                }
            } finally {src.UnlockBits(data);}
        }
    }
}
'@
$root = Split-Path $PSScriptRoot -Parent
[SkyAsset]::Convert((Join-Path $root 'assets/sky/eso0932a.jpg'), (Join-Path (Join-Path $root 'assets/sky') $OutputFile), $Width)

