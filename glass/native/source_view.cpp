#include "grains.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace nl::glass {
// Part of Grains (grains.h): what Source is shown of them, and only while Source draws the world. There each corner goes through the game's mesh library, on the
// game's own thread, at a fifth of a microsecond or so. So what lies is told once, for its square of floor or for the thing that bears it: what comes to lie
// there is one more layer, and what is taken away has the square told again. Squares belong to the floor and not to the eye: whoever walks past has nothing told
// again. What moves is told with each picture, as much of it as there is time for. A die is three of its sides; one alone while there is too much to tell, and
// the others after a while of peace.
namespace {
constexpr float kAgain=.12f;          // seconds between two tellings of a square in which something stirs
constexpr float kCalm=1;              // of peace, after which one is told as it stays
constexpr float kStands=.06f;         // without a move, after which a thing is no longer shown ahead of where it is
constexpr unsigned kAtOnce=64;        // so many new ones are told without waiting
constexpr unsigned kLayers=6;         // so many before a square is told as a whole
constexpr std::size_t kPlenty=1200;   // more grains to be told than this: one side of each
constexpr std::size_t kOwn=60;        // a square with more has a mesh of its own, the others share one between sixteen (as in grains.cpp)
constexpr float kReach=500,kFar=2000; // what moves is one mesh as far as this from the nearest of them; from here on a single die is no longer seen
constexpr std::size_t kStreams=4,kQuad=28;
std::uint64_t mixed(std::uint64_t key,std::uint64_t n) { // so that the sum over some squares tells which of them has changed
  std::uint64_t h=(key+n*0x9e3779b97f4a7c15ull)*0xbf58476d1ce4e5b9ull;h^=h>>27;h*=0x94d049bb133111ebull;return h^(h>>31);
}
float chance(std::uint32_t seed,unsigned which) { std::uint32_t h=(seed+which)*2654435761u;h^=h>>15;h*=2246822519u;return static_cast<float>((h^(h>>13))>>8)*(1.0f/16777216); }
// Of a grain: the side that looks most the way given, the last, and with it one of each other pair that lie across from one another: of what moves those that
// the eye sees, of what lies by chance, so that from wherever one looks later at least one of the two is broad. The corners and the pictures are the path tracer's.
enum class Sides { One,Seen,Any };
V3 unit(V3 v) { const float l=v.length();return l>1e-6f?v*(1/l):V3{0,0,1}; }
void sides(SourceMesh& out,GrainShape shape,V3 at,Turn q,float size,float longer,std::uint8_t look,std::uint32_t seed,V3 way,Sides which) {
  if(shape==GrainShape::Flake) {
    V3 c[4];flake_corners(size,longer,look,c);for(auto& p:c)p=at+q(p);
    const V3 n=q({0,0,1});out.quad(c,n.dot(way)<0?n*-1:n,7u+look);return;
  }
  V3 c[8],n[6];die_corners(size,seed,c);for(auto& p:c)p=at+q(p);
  std::size_t best=0;for(std::size_t s=0;s<6;++s) { const auto& k=kDieSides[s];n[s]=unit((c[k[2]]-c[k[0]]).cross(c[k[3]]-c[k[1]]));if(n[s].dot(way)>n[best].dot(way))best=s; }
  auto side=[&](std::size_t s) { const auto& k=kDieSides[s];const V3 corners[4]={c[k[0]],c[k[1]],c[k[2]],c[k[3]]};out.quad(corners,n[s],die_side(seed,static_cast<unsigned>(s))); };
  static constexpr std::size_t pairs[3][2]={{0,5},{1,3},{2,4}};
  if(which!=Sides::One)for(unsigned k=0;k<3;++k)if(const auto a=pairs[k][0],b=pairs[k][1];best!=a && best!=b)side((which==Sides::Any?chance(seed,81+k)<.5f:n[a].dot(way)>0)?a:b);
  side(best);
}
std::uint8_t* number(std::uint8_t* to,float v,float one) {
  const float n=v*one+32768.5f;const auto word=static_cast<unsigned>(n>0?std::min(n,65535.0f):0.0f); // (no number at all: 0)
  to[0]=static_cast<std::uint8_t>(word&255);to[1]=static_cast<std::uint8_t>(word>>8);return to+2;
}
}

void SourceMesh::quad(const V3 (&corners)[4],V3 normal,unsigned look) {
  const auto size=quads.size();quads.resize(size+kQuad);auto* to=quads.data()+size;const float one=1/unit;float far=0;
  for(const auto& c:corners) { const V3 d=c-origin;to=number(to,d.x,one);to=number(to,d.y,one);to=number(to,d.z,one);far=std::max({far,std::abs(d.x),std::abs(d.y),std::abs(d.z)}); }
  for(const float v:{normal.x,normal.y,normal.z})*to++=static_cast<std::uint8_t>(static_cast<int>(std::clamp(v,-1.0f,1.0f)*127+128.5f));
  *to=static_cast<std::uint8_t>(look);reach=std::max(reach,far*1.7321f);
}
void SourceMesh::web(const float (&corners)[4][4]) {
  const auto size=quads.size();quads.resize(size+32);auto* to=quads.data()+size;const float one=1/unit;
  for(const auto& c:corners) { to=number(to,c[0],one);to=number(to,c[1],one);to=number(to,c[2],1/kPicture);to=number(to,c[3],1/kPicture);reach=std::max(reach,std::max(std::abs(c[0]),std::abs(c[1]))*1.4143f); }
}

void Grains::source_open() {
  source_close();views_=static_cast<std::uint16_t>(views_%(kComing-1)+1);
  view_=views_;opened_=-1;room_=~0u;wide_=true;++changes_;
  for(auto& [k,p]:plots_)p.own=false;
  for(auto& [k,b]:bearers_)b.went=true;
}
void Grains::source_close() {
  view_=0;told_squares_.clear();told_loads_.clear();due_.clear();calm_.clear();untold_.clear();stream_.clear();vanished_.clear();
  streamed_=told_=0;streams_=prepared_=false;telling_={};
}
template<class F> void Grains::squares_of(std::uint64_t square,const Told& t,F&& f) {
  if(square%2==0) { if(const auto it=plots_.find(square/2);it!=plots_.end())f(it->second);return; }
  for(int x=0;x<4;++x)for(int y=0;y<4;++y)if(const auto it=plots_.find(key(t.x*4+x,t.y*4+y,t.z));it!=plots_.end() && !it->second.own)f(it->second);
}
float Grains::source_plan(V3 eye,V3 ahead,double time,unsigned moving,unsigned most) {
  if(!view_)return -1;
  if(opened_<0)opened_=time;
  now_=static_cast<float>(time-opened_);eye_now_=eye;ahead_now_=ahead;if(moving)moving_=moving;
  const bool ready=std::exchange(prepared_,false);if(!ready)waits_=work_out(std::min(moving,most));
  stream_on_=moving>0;return waits_;
}
// At the end of a step, on its thread: by where one looked last, what the next plan would work out on the game's.
void Grains::source_prepare(float seconds,unsigned most) { if(view_ && opened_>=0) { now_+=seconds;waits_=work_out(std::min(moving_,most));prepared_=true; } }
float Grains::work_out(unsigned moving) {
  const V3 eye=eye_now_,ahead=ahead_now_;++plan_;due_.clear();calm_.clear();untold_.clear();
  const bool still=awake_.empty() && laid_.empty();float wait=1e9f;std::size_t many=0;const auto coming=static_cast<std::uint16_t>(view_|kComing);
  auto worth=[&](V3 at,float since) { const V3 d=at-eye;return (.05f+now_-since)/(1+d.dot(d)*(1.0f/360000)); };
  // f(f): every grain that the mesh is to show. whole: what it shows is no longer true for other reasons than that one is gone.
  auto consider=[&](std::uint64_t which,Told& t,bool load,V3 at,bool whole,auto&& every_one) {
    if(t.last!=t.now) { if(t.last)t.stirred=now_;t.last=t.now; }
    const float peace=t.stirred+kCalm-now_;
    // As long as its mesh goes over in parts nobody sees what is new in it: that is still shown with what moves.
    const bool parts=telling_.kind && telling_.key==which && (telling_.kind==SourceMesh::Load)==load;
    if(t.now==t.changes) {
      if(parts) { every_one([&](Rest& r,const Bearer* on) { if(r.told==coming)untold_.push_back({&r,on}); });return; }
      if(t.full && t.layers<3)return;
      if(peace<=0)calm_.push_back({which,worth(at,t.at),load,true,true});else wait=std::min(wait,peace);
      return;
    }
    unsigned old=0,fresh=0;
    every_one([&](Rest& r,const Bearer* on) { if(r.told==view_) { ++old;return; }++(r.told==coming?old:fresh);untold_.push_back({&r,on}); });
    if(t.waits==plan_) { wait=std::min(wait,kAgain);return; }
    whole=whole || !t.there || old<t.count || !fresh || t.layers>=kLayers;
    if(const float in=still || (fresh>=kAtOnce && old>=t.count)?0:t.at+kAgain-now_;in>0) { wait=std::min(wait,in);return; }
    due_.push_back({which,worth(at,t.at)*(t.there?1:2),load,whole,false});many+=fresh+(whole?old:0);
  };
  for(auto& [k,p]:plots_) {
    if(p.empty()) { p.own=false;continue; }
    if(p.count()>kOwn)p.own=true; // for good: what goes over to the others' mesh and back would be told four times
    const auto sixteen=block(p)*2+1;auto& t=told_squares_[p.own?k*2:sixteen];
    if(t.seen!=plan_) {
      if(!t.seen) { t.at=now_;t.stirred=-1e9f;t.x=p.own?p.x:p.x>>2;t.y=p.own?p.y:p.y>>2;t.z=p.z; }
      t.seen=plan_;t.now=0;
    }
    t.now+=mixed(k,p.changes);if(!t.last)t.stirred=std::max(t.stirred,now_-(clock_-p.stirred));
    // The mesh it leaves shows it until it has one of its own.
    if(p.own && !t.there)if(const auto left=told_squares_.find(sixteen);left!=told_squares_.end() && left->second.there)left->second.waits=plan_;
  }
  for(auto it=told_squares_.begin();it!=told_squares_.end();) {
    auto& [which,t]=*it;
    if(t.seen!=plan_ && t.waits!=plan_) { if(t.there)vanished_.emplace_back(which,false);it=told_squares_.erase(it);continue; }
    if(t.seen!=plan_)t.now=1; // all its squares have left it, and one of them is still waiting
    const float side=which%2?kSquare*4.0f:kSquare*1.0f;
    consider(which,t,false,V3{(t.x+.5f)*side,(t.y+.5f)*side,t.z*16.0f},false,[&](auto&& f) { squares_of(which,t,[&](Plot& p) { for(auto& part:p.parts)for(auto& r:part.rest)f(r,nullptr); }); });
    ++it;
  }
  for(auto& [thing,b]:bearers_)if(!b.rest.empty()) {
    auto& t=told_loads_[thing];if(!t.seen) { t.at=now_;t.stirred=still?-1e9f:now_; }
    if(b.ahead || (b.went && b.velocity.z>0))wait=std::min(wait,b.ahead?std::max(0.0f,b.since+kStands-now_):kStands);
    t.seen=plan_;t.now=mixed(thing,b.changes);auto& load=b;
    consider(thing,t,true,b.middle(),t.frame!=b.frame,[&](auto&& f) { for(auto& r:load.rest)f(r,&load); });
  }
  for(auto it=told_loads_.begin();it!=told_loads_.end();) {
    if(it->second.seen!=plan_) { if(it->second.there)vanished_.emplace_back(it->first,true);it=told_loads_.erase(it); } else ++it;
  }
  const auto later=[](const Due& a,const Due& b) { return a.score!=b.score?a.score<b.score:a.key<b.key; };
  std::sort(due_.begin(),due_.end(),later);std::sort(calm_.begin(),calm_.end(),later);for(auto& d:due_)d.full=many<=kPlenty;
  // Nothing moves any more: what is still to be told stays where it was seen last until all of it lies in its square.
  if(moving && still) {
    if(streams_ && due_.empty() && !telling_.kind) { stream_.clear();streamed_=0;stream_.emplace_back().kind=SourceMesh::Moving; }
  } else if(moving) {
    // There is less room for it as soon as there is more to tell, and more again little by little: a hundred dice that come back at once and go with the next
    // picture are seen to blink.
    room_=room_>=moving?moving:std::min(moving,room_+1+moving/32);moving=room_;
    // The nearest, those before the eye, and of what is equally far those that the picture before had: new ones never push out one that one sees fly or, still less, lie.
    struct Pick { float far;std::uint32_t which; };std::vector<Pick> picks;picks.reserve(awake_.size()+untold_.size());
    const auto place=[&](const Untold& u) { if(!u.on)return u.grain->p;const auto w=where(*u.on);const V3 p=u.grain->p;return V3{w[0]*p.x+w[1]*p.y+w[2]*p.z+w[3],w[4]*p.x+w[5]*p.y+w[6]*p.z+w[7],w[8]*p.x+w[9]*p.y+w[10]*p.z+w[11]}; };
    auto want=[&](V3 at,std::uint32_t seed,float shown,std::size_t which) {
      const V3 d=at-eye;const float far=d.dot(d);if(far>kFar*kFar)return;
      picks.push_back({(far+400)*(1+2*chance(seed,77))*(d.dot(ahead)<-64?30.0f:1.0f)*shown,static_cast<std::uint32_t>(which)});
    };
    for(std::size_t i=0;i<awake_.size();++i) { auto& g=awake_[i];want(g.p,g.seed,g.shown?.1f:1,i);g.shown=false; }
    for(std::size_t i=0;i<untold_.size();++i) { auto& u=untold_[i];want(place(u),u.grain->seed,u.grain->told?.03f:1,awake_.size()+i);if(u.grain->told!=coming)u.grain->told=0; }
    const auto nearer=[](const Pick& a,const Pick& b) { return a.far!=b.far?a.far<b.far:a.which<b.which; };
    if(picks.size()>moving) { std::nth_element(picks.begin(),picks.begin()+moving,picks.end(),nearer);picks.resize(moving); }
    std::sort(picks.begin(),picks.end(),nearer);
    wide_=picks.size()*(wide_?3:4)<=moving;const auto how=wide_?Sides::Seen:Sides::One; // (not to and fro when there is just room for them)
    stream_.clear();streamed_=0;
    for(const auto& pick:picks) {
      const bool lies=pick.which>=awake_.size();auto* u=lies?&untold_[pick.which-awake_.size()]:nullptr;const V3 at=lies?place(*u):awake_[pick.which].p;
      std::size_t n=0;while(n<stream_.size() && std::max({std::abs(at.x-stream_[n].origin.x),std::abs(at.y-stream_[n].origin.y),std::abs(at.z-stream_[n].origin.z)})>kReach)++n;
      if(n==kStreams)continue;
      if(n==stream_.size()) { // (told from one of them, as a square is: where that is there is light, and no floor or wall)
        auto& m=stream_.emplace_back();m.kind=SourceMesh::Moving;m.key=n;m.origin=at;m.unit=1/64.0f;m.quads.reserve(picks.size()*kQuad*(how==Sides::One?1:3));
      }
      if(lies) { auto& r=*u->grain;if(!r.told)r.told=kComing;sides(stream_[n],r.shape,at,u->on?(u->on->turn*r.q).unit():r.q,r.size,r.longer,r.look,r.seed,eye-at,how); }
      else { auto& g=awake_[pick.which];g.shown=true;sides(stream_[n],g.shape,at,g.q,g.size,g.longer,g.look,g.seed,eye-at,how); }
    }
    if(!stream_.empty())streams_=true;else if(streams_)stream_.emplace_back().kind=SourceMesh::Moving; // those that move are too far away
  }
  if(!due_.empty() || !calm_.empty() || !vanished_.empty() || telling_.kind || streams_ || (!moving && !untold_.empty()))return 0;
  return wait<1e8f?wait:-1;
}
bool Grains::source_moving(SourceMesh& out) {
  if(!stream_on_ || streamed_>=stream_.size())return false;
  out=std::move(stream_[streamed_++]);out.last=streamed_==stream_.size();
  if(out.quads.empty())streams_=false; // (not before: above sixty pictures a second most plans are for one that does not ask for what moves, and take nothing of it over)
  return true;
}
// Makes the mesh of a square or of what lies on a thing, all of it or what is new.
void Grains::tell(const Due& due) {
  auto& table=due.load?told_loads_:told_squares_;const auto it=table.find(due.key);if(it==table.end())return;
  auto& t=it->second;const Bearer* on=nullptr;
  if(due.load) { const auto b=bearers_.find(static_cast<std::uint32_t>(due.key));if(b==bearers_.end())return;on=&b->second;telling_in_=on->frame; }
  struct One { Rest* r;bool buried; };std::vector<One> all;
  auto take=[&](Rest& r,bool buried) { if(due.whole || r.told!=view_)all.push_back({&r,buried}); };
  if(on)for(auto& r:bearers_.at(static_cast<std::uint32_t>(due.key)).rest)take(r,false);
  else squares_of(due.key,t,[&](Plot& p) { for(auto& part:p.parts)for(auto& r:part.rest)take(r,r.p.z+tall(r)<r.floor+height(r.p.x,r.p.y,r.floor+.5f)-.4f); });
  V3 middle;for(const auto& o:all)middle=middle+o.r->p*(1.0f/static_cast<float>(all.size()));
  // It is told from one of them, the one nearest to their middle: where that is there is room, and light.
  auto& m=telling_;m={};told_=0;m.kind=due.load?SourceMesh::Load:SourceMesh::Floor;m.key=due.key;m.whole=due.whole;
  float near=1e30f,reach=0;for(const auto& o:all)if(const float d=(o.r->p-middle).length();d<near) { near=d;m.origin=o.r->p; }
  for(const auto& o:all)reach=std::max(reach,(o.r->p-m.origin).length()+16);
  while(reach>32000*m.unit)m.unit*=2;
  // One side alone is the one towards the eye of now, three are for good: the upper one and what stands beside it.
  m.quads.reserve(all.size()*kQuad*(due.full?3:1));const V3 up=on?on->up:V3{0,0,1},eye=on?on->turn.conjugated()(eye_now_-on->position):eye_now_;
  for(const auto& o:all) { auto& r=*o.r;if(r.told!=view_)r.told=static_cast<std::uint16_t>(view_|kComing);if(!o.buried)sides(m,r.shape,r.p,r.q,r.size,r.longer,r.look,r.seed,due.full?up:eye-r.p,due.full?Sides::Any:Sides::One); }
  t.count=(due.whole?0:t.count)+static_cast<unsigned>(all.size());t.layers=static_cast<std::uint8_t>(due.whole?1:t.layers+1);
  t.changes=t.now;t.there=true;t.full=due.full && (due.whole || t.full);t.at=now_;
}
bool Grains::source_still(SourceMesh& out,unsigned quads,bool calm) {
  if(!telling_.kind && !vanished_.empty()) { // (never between two parts of a mesh)
    out={};out.kind=vanished_.back().second?SourceMesh::Load:SourceMesh::Floor;out.key=vanished_.back().first;vanished_.pop_back();return true;
  }
  if(!quads)return false;
  if(!telling_.kind) {
    auto& list=due_.empty() && calm?calm_:due_;if(list.empty())return false;
    const Due next=list.back();list.pop_back();tell(next);if(!telling_.kind)return source_still(out,quads,calm);
  }
  const auto all=telling_.quads.size()/kQuad,n=std::min<std::size_t>(all-told_,quads);
  out.kind=telling_.kind;out.key=telling_.key;out.whole=telling_.whole;out.origin=telling_.origin;out.reach=telling_.reach;out.unit=telling_.unit;
  const auto from=telling_.quads.begin()+static_cast<std::ptrdiff_t>(told_*kQuad);out.quads.assign(from,from+static_cast<std::ptrdiff_t>(n*kQuad));
  told_+=n;out.last=told_==all;if(!out.last)return true;
  const auto there=[&](Rest& r) { if(r.told==static_cast<std::uint16_t>(view_|kComing))r.told=view_; };
  if(telling_.kind!=SourceMesh::Load) { if(const auto t=told_squares_.find(telling_.key);t!=told_squares_.end())squares_of(telling_.key,t->second,[&](Plot& p) { for(auto& part:p.parts)for(auto& r:part.rest)there(r); }); }
  else if(const auto t=told_loads_.find(telling_.key);t!=told_loads_.end()) {
    t->second.frame=telling_in_;t->second.placed=true;if(const auto b=bearers_.find(static_cast<std::uint32_t>(telling_.key));b!=bearers_.end()) { b->second.went=true;for(auto& r:b->second.rest)there(r); }
  }
  telling_.kind=0;return true;
}
void Grains::Placed::pack(std::vector<std::uint8_t>& to) const {
  auto put=[&](std::uint32_t v,int bytes) { for(int i=0;i<bytes;++i)to.push_back(static_cast<std::uint8_t>(v>>(i*8))); };
  put(static_cast<std::uint32_t>(key),4);
  for(const std::size_t i:{3u,7u,11u})put(static_cast<std::uint32_t>(std::llround(std::clamp(static_cast<double>(place[i]),-3e7,3e7)*64)+2147483648ll),4);
  for(const std::size_t i:{0u,1u,2u,4u,5u,6u,8u,9u,10u})put(static_cast<std::uint32_t>(std::lround(std::clamp(place[i],-1.0f,1.0f)*32767)+32768),2);
}
// Only in the frame that the mesh was made in: it stays where it was until the whole of the next one is there. A lift that has stopped has no more steps, and what lies on it
// would hang above its floor by what it was ahead of it on the way.
void Grains::source_places(std::vector<Placed>& out) {
  for(auto& [thing,b]:bearers_)if(b.went || (b.ahead && now_>=b.since+kStands))if(const auto t=told_loads_.find(thing);t!=told_loads_.end() && t->second.placed && t->second.frame==b.frame) {
    auto at=where(b);if(!b.went)at[11]=b.position.z;b.ahead=at[11]!=b.position.z;b.since=now_;b.went=false;out.push_back({thing,at});
  }
}
}
