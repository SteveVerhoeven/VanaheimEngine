#pragma once
#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>
#include <vector>

// Single planar walk surface in metres. Carve expanded obstacle footprints out
// of the deck, then link convex rectangles through shared edges (portals).
namespace Navigation {
struct Point {float x=0,z=0;};
inline float Distance(Point a,Point b){return std::hypot(a.x-b.x,a.z-b.z);}
struct Rect {
    float x0=0,z0=0,x1=0,z1=0;
    bool Valid() const {
        return std::isfinite(x0) && std::isfinite(x1) && std::isfinite(z0) &&
            std::isfinite(z1) && x1>x0 && z1>z0;
    }
    Point Center() const {return {(x0+x1)*.5f,(z0+z1)*.5f};}
    bool Contains(Point p) const {return p.x>=x0 && p.x<=x1 && p.z>=z0 && p.z<=z1;}
    Rect Expand(float r) const {return {x0-r,z0-r,x1+r,z1+r};}
    // Clip the segment against both slabs. Even touching a blocked corner
    // disallows a shortcut between diagonally adjacent regions.
    bool Intersects(Point a,Point b) const {
        double first=0,last=1;
        const auto clip=[&](double v,double w,double lo,double hi){
            if(w==v)return v>=lo && v<=hi;
            double enter=(lo-v)/(w-v),leave=(hi-v)/(w-v);
            if(enter>leave)std::swap(enter,leave);
            first=(std::max)(first,enter);
            last=(std::min)(last,leave);
            return first<=last;
        };
        return clip(a.x,b.x,x0,x1) && clip(a.z,b.z,z0,z1);
    }
};
using Path=std::vector<Point>;
inline float Length(const Path& path){
    float length=0;
    for(size_t i=1;i<path.size();++i)length+=Distance(path[i-1],path[i]);
    return length;
}

// Signed horizontal bearing relative to a +Z heading. Classify by angle
// so a sharp turn does not turn into "Ahead" near a waypoint.
inline float TurnDegrees(Point from,Point to,float yaw){
    const float x=to.x-from.x,z=to.z-from.z;
    if(x==0 && z==0)return 0;
    const float c=std::cos(yaw),s=std::sin(yaw);
    return std::atan2(x*c-z*s,x*s+z*c)*57.2957795f;
}

class Mesh {
    struct Link {size_t to; Point crossing; float cost;};
    struct Cell {Rect area; std::vector<Link> links;};
    std::vector<Cell> cells;
    std::vector<Rect> walls;
    Rect bounds;
    static constexpr float epsilon=.0001f;
    static constexpr size_t limit=512;
    size_t Locate(Point p) const {
        if(Walkable(p))
            for(size_t i=0;i<cells.size();++i)if(cells[i].area.Contains(p))return i;
        return cells.size();
    }
    static void Connect(Cell& a,Cell& b,size_t i,size_t j){
        const auto& u=a.area;
        const auto& v=b.area;
        const float x0=(std::max)(u.x0,v.x0),x1=(std::min)(u.x1,v.x1);
        const float z0=(std::max)(u.z0,v.z0),z1=(std::min)(u.z1,v.z1);
        if(!((x0==x1 && z1-z0>epsilon) || (z0==z1 && x1-x0>epsilon)))return;
        const Point mid{(x0+x1)*.5f,(z0+z1)*.5f};
        const float cost=Distance(u.Center(),mid)+Distance(mid,v.Center());
        a.links.push_back({j,mid,cost});
        b.links.push_back({i,mid,cost});
    }
public:
    bool Build(Rect deck,const std::vector<Rect>& obstacles,float radius){
        cells.clear();
        walls.clear();
        bounds=deck.Expand(-radius);
        if(!bounds.Valid() || !(radius>=0) || obstacles.size()>limit)return false;
        std::vector<Rect> pieces{bounds},next;
        for(const auto& rect:obstacles){
            if(!rect.Valid())return false;
            const auto wall=rect.Expand(radius);
            walls.push_back(wall);
            next.clear();
            const auto keep=[&](Rect r){
                if(r.x1-r.x0>epsilon && r.z1-r.z0>epsilon)next.push_back(r);
            };
            for(const auto& tile:pieces){
                const float l=(std::max)(tile.x0,wall.x0),r=(std::min)(tile.x1,wall.x1);
                const float b=(std::max)(tile.z0,wall.z0),t=(std::min)(tile.z1,wall.z1);
                if(l>=r || b>=t){next.push_back(tile);continue;}
                keep({tile.x0,tile.z0,l,tile.z1});
                keep({r,tile.z0,tile.x1,tile.z1});
                keep({l,tile.z0,r,b});
                keep({l,t,r,tile.z1});
            }
            if(next.empty() || next.size()>limit)return false;
            pieces.swap(next);
        }
        for(const auto& area:pieces)cells.push_back({area,{}});
        for(size_t i=0;i<cells.size();++i)
            for(size_t j=i+1;j<cells.size();++j)Connect(cells[i],cells[j],i,j);
        return true;
    }
    size_t Count() const {return cells.size();}
    // Read-only diagnostic view of the exact clearance-expanded obstacles used by Clear().
    const std::vector<Rect>& Blocked() const {return walls;}
    const Rect& Bounds() const {return bounds;}
    const Rect& Area(size_t i) const {return cells.at(i).area;}
    bool Walkable(Point p) const {
        if(cells.empty() || !bounds.Contains(p))return false;
        for(const auto& wall:walls)if(wall.Contains(p))return false;
        return true;
    }
    bool Clear(Point a,Point b) const {
        if(cells.empty() || !bounds.Contains(a) || !bounds.Contains(b))return false;
        for(const auto& wall:walls)if(wall.Intersects(a,b))return false;
        return true;
    }
    // Refresh a cached route for a small movement. Never discard a close
    // corner until the player capsule can reach the following waypoint.
    bool AdvanceRoute(Path& path,Point now) const {
        if(path.size()<2)return false;
        size_t next=1;
        while(next+1<path.size() && Distance(now,path[next])<=.35f &&
              Clear(now,path[next+1]))++next;
        if(!Clear(now,path[next]))return false;
        if(next>1)path.erase(path.begin()+1,path.begin()+next);
        path.front()=now;
        return true;
    }
    // A* over cell centres, then remove intermediate crossings only where
    // the whole swept path is clear. Empty means invalid or unreachable.
    Path Find(Point start,Point goal) const {
        const size_t n=cells.size(),source=Locate(start),target=Locate(goal);
        if(source==n || target==n)return {};
        if(Clear(start,goal))return {start,goal};
        struct Visit {
            size_t cell;
            float cost,estimate;
            bool operator<(const Visit& rhs) const {
                return estimate!=rhs.estimate?estimate>rhs.estimate:cell>rhs.cell;
            }
        };
        std::priority_queue<Visit> open;
        std::vector<float> costs(n,(std::numeric_limits<float>::max)());
        std::vector<size_t> previous(n,n);
        Path portal(n);
        const Point end=cells[target].area.Center();
        costs[source]=0;
        open.push({source,0,0});
        while(!open.empty()){
            const auto current=open.top();
            open.pop();
            if(current.cost>costs[current.cell])continue;
            if(current.cell==target)break;
            for(const auto& edge:cells[current.cell].links){
                const float g=current.cost+edge.cost;
                if(g>=costs[edge.to])continue;
                costs[edge.to]=g;
                previous[edge.to]=current.cell;
                portal[edge.to]=edge.crossing;
                open.push({edge.to,g,g+Distance(cells[edge.to].area.Center(),end)});
            }
        }
        if(previous[target]==n)return {};
        Path reverse{goal};
        // Two portals can share a side of one cell with a wall between
        // them. Retain the interior centres until shortcut testing.
        for(size_t i=target;i!=source;i=previous[i]){
            reverse.push_back(cells[i].area.Center());
            reverse.push_back(portal[i]);
        }
        reverse.push_back(cells[source].area.Center());
        Path result{start};
        while(!reverse.empty()){
            size_t i=0;
            while(i<reverse.size() && !Clear(result.back(),reverse[i]))++i;
            if(i==reverse.size())return {};
            result.push_back(reverse[i]);
            reverse.resize(i);
        }
        // Long, narrow cells can put the portal midpoint far from a turn.
        // Pull bends inward while keeping both neighbouring segments clear.
        for(size_t i=1;i+1<result.size();++i){
            const auto a=result[i-1],b=result[i+1],corner=result[i];
            const Point mid{(a.x+b.x)*.5f,(a.z+b.z)*.5f};
            float lo=0,hi=1;
            for(int step=0;step<7;++step){
                const float f=(lo+hi)*.5f;
                const Point p{corner.x+(mid.x-corner.x)*f,corner.z+(mid.z-corner.z)*f};
                if(Clear(a,p) && Clear(p,b)){result[i]=p;lo=f;}
                else hi=f;
            }
        }
        return result;
    }
};
}
