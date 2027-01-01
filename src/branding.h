#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
namespace branding {
inline void DrawMark(Gdiplus::Graphics& g,Gdiplus::RectF bounds){
 using namespace Gdiplus; auto state=g.Save();
 float scale=std::min(bounds.Width/100.f,bounds.Height/100.f);
 g.TranslateTransform(bounds.X+(bounds.Width-100*scale)/2,bounds.Y+(bounds.Height-100*scale)/2);g.ScaleTransform(scale,scale);
 g.SetSmoothingMode(SmoothingModeAntiAlias);
 // Blue-to-violet orbital ribbons around the central golden lightning bolt.
 Pen orbit1(Color(255,0,190,255),7.f);orbit1.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
 Pen orbit2(Color(255,0,92,255),5.f);orbit2.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
 Pen orbit3(Color(255,184,0,255),4.f);orbit3.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
 GraphicsPath left;left.AddBezier(8,58,15,35,37,25,53,20);g.DrawPath(&orbit1,&left);
 GraphicsPath lower;lower.AddBezier(15,73,33,94,67,91,88,66);g.DrawPath(&orbit1,&lower);
 GraphicsPath right;right.AddBezier(55,17,84,4,99,22,96,39);g.DrawPath(&orbit3,&right);
 GraphicsPath sweep;sweep.AddBezier(5,65,18,86,49,87,78,70);g.DrawPath(&orbit2,&sweep);
 GraphicsPath bolt;PointF boltPoints[]={PointF(61,3),PointF(34,49),PointF(49,48),PointF(36,96),PointF(73,43),PointF(55,46)};bolt.AddPolygon(boltPoints,6);
 LinearGradientBrush gold(Point(38,10),Point(65,91),Color(255,255,246,0),Color(255,255,74,0));
 Pen edge(Color(255,255,165,0),1.4f);g.FillPath(&gold,&bolt);g.DrawPath(&edge,&bolt);
 Pen shine(Color(210,255,255,130),1.6f);g.DrawLine(&shine,57,12,39,47);
 g.Restore(state);
}
}
