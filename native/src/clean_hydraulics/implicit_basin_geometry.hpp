#pragma once
#include "field_adapter.hpp"
#include <vector>
#include <optional>
#include <numeric>

namespace sandbox::clean_hydraulics::implicit_geometry {
// Local metres inside one native SDF root. This experimental geometry uses
// the conforming piecewise-affine interpolant, NOT exact trilinear geometry.
using Point=std::array<double,3>;
using Polygon=std::vector<Point>;
using Polyhedron=std::vector<Polygon>;
inline constexpr double epsilon=1e-10;
inline Point add(Point a,const Point& b){for(int i=0;i<3;++i)a[i]+=b[i];return a;}
inline Point sub(Point a,const Point& b){for(int i=0;i<3;++i)a[i]-=b[i];return a;}
inline Point mul(Point a,double b){for(auto& v:a)v*=b;return a;}
inline double dot(const Point& a,const Point& b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline Point cross(const Point& a,const Point& b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
inline double norm2(const Point& a){return dot(a,a);}
inline bool same(const Point& a,const Point& b){return norm2(sub(a,b))<=epsilon*epsilon;}
inline void unique_push(Polygon& p,const Point& v){if(std::none_of(p.begin(),p.end(),[&](const Point& q){return same(q,v);}))p.push_back(v);}
inline double area(const Polygon& p){
    double a=0;
    for(std::size_t i=2;i<p.size();++i)a+=std::sqrt(norm2(cross(sub(p[i-1],p[0]),sub(p[i],p[0]))))*0.5;
    return a;
}
// Retain f>=0 closure. Strictly positive area/volume is required by callers.
template<class F> Polygon clip_polygon(const Polygon& p,F f){
    Polygon out;
    if(p.empty())return out;
    Point a=p.back();double fa=f(a);
    for(const auto& b:p){
        const double fb=f(b);
        if((fa>=0)!=(fb>=0))unique_push(out,add(a,mul(sub(b,a),fa/(fa-fb))));
        if(fb>=0)unique_push(out,b);
        a=b;fa=fb;
    }
    return area(out)>epsilon?out:Polygon{};
}
inline Polygon sort_cap(Polygon p){
    if(p.size()<3)return {};
    Point center{};
    for(const auto& v:p)center=add(center,v);
    center=mul(center,1.0/double(p.size()));
    const Point u=sub(p.front(),center);
    Point n{};
    for(std::size_t i=1;i<p.size();++i){
        n=cross(u,sub(p[i],center));
        if(norm2(n)>epsilon*epsilon)break;
    }
    if(norm2(n)<=epsilon*epsilon)return {};
    n=mul(n,1.0/std::sqrt(norm2(n)));
    const Point v=cross(n,u);
    std::sort(p.begin(),p.end(),[&](const Point& a,const Point& b){
        const Point da=sub(a,center),db=sub(b,center);
        const double aa=std::atan2(dot(da,v),dot(da,u)),bb=std::atan2(dot(db,v),dot(db,u));
        if(aa!=bb)return aa<bb;
        return norm2(da)<norm2(db);
    });
    return area(p)>epsilon?p:Polygon{};
}
// Convex half-space clipping. Faces have cyclic vertices; orientation is
// immaterial for the local-centroid volume integral.
template<class F> Polyhedron clip_polyhedron(const Polyhedron& poly,F f){
    bool positive=false,negative=false;
    for(const auto& face:poly)for(const auto& p:face){const double d=f(p);positive|=d>0;negative|=d<0;}
    if(!positive)return {};
    if(!negative)return poly;
    Polyhedron out;Polygon cap;
    for(const auto& face:poly){
        auto clipped=clip_polygon(face,f);
        for(const auto& p:clipped)if(std::abs(f(p))<=epsilon)unique_push(cap,p);
        if(!clipped.empty())out.push_back(std::move(clipped));
    }
    // A cut face may have degenerated to an edge or a point. The remaining
    // nondegenerate faces still supply the intersection polygon's vertices.
    cap=sort_cap(std::move(cap));if(!cap.empty())out.push_back(std::move(cap));
    return out;
}
inline double volume(const Polyhedron& p){
    Point c{};std::size_t count=0;
    for(const auto& f:p)for(const auto& v:f){c=add(c,v);++count;}
    if(!count)return 0;
    c=mul(c,1.0/double(count));
    double sum=0;
    for(const auto& f:p)for(std::size_t i=2;i<f.size();++i)
        sum+=std::abs(dot(sub(f[0],c),cross(sub(f[i-1],c),sub(f[i],c))))/6.0;
    return sum;
}
inline constexpr std::array<std::array<int,3>,6> permutations{{{0,1,2},{0,2,1},{1,0,2},{1,2,0},{2,0,1},{2,1,0}}};
inline constexpr std::array<std::array<int,3>,4> faces{{{0,1,2},{0,1,3},{0,2,3},{1,2,3}}};
using Tetra=std::array<Point,4>;
inline Tetra tetra(int part){
    const auto& order=permutations[std::size_t(part)];
    Tetra t{};t[1][order[0]]=1;t[2]=t[1];t[2][order[1]]=1;t[3]={1,1,1};return t;
}
inline std::size_t corner_index(const Point& p){return std::size_t(p[2])*4+std::size_t(p[0])*2+std::size_t(p[1]);}
struct Affine {
    double c=0;Point gradient{};
    double operator()(const Point& p)const{return c+dot(gradient,p);}
};
inline Affine affine(const FieldCell& field,int part){
    const auto t=tetra(part);Affine a;a.c=field.corners[0];
    const auto& order=permutations[std::size_t(part)];
    for(int i=0;i<3;++i)a.gradient[order[i]]=double(field.corners[corner_index(t[i+1])])-double(field.corners[corner_index(t[i])]);
    return a;
}
inline Polyhedron tetrahedron(int part){
    const auto t=tetra(part);Polyhedron poly;
    for(const auto& f:faces)poly.push_back({t[f[0]],t[f[1]],t[f[2]]});
    return poly;
}
inline bool contains_tetra(const Point& p,int part){
    if(std::any_of(p.begin(),p.end(),[](double v){return v<0||v>1;}))return false;
    const auto& q=permutations[std::size_t(part)];
    return p[q[0]]+epsilon>=p[q[1]]&&p[q[1]]+epsilon>=p[q[2]];
}
inline double minimum_y(const Polygon& p){
    double v=std::numeric_limits<double>::infinity();
    for(const auto& a:p)v=std::min(v,a[1]);
    return v;
}
// For a native root, the difference between the trilinear SDF and the
// piecewise affine interpolant is zero iff all six gradients agree. Report
// non-affine roots explicitly; no claim that the approximate portal topology
// is equivalent to the actual trilinear field.
inline bool non_affine(const FieldCell& f){
    const auto a=affine(f,0);
    for(int i=1;i<6;++i)if(norm2(sub(a.gradient,affine(f,i).gradient))>epsilon*epsilon)return true;
    return false;
}
}
