#include "world.h"
#include "fixture.h"
#include "nl_test.h"
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>

using namespace nl::glass;
namespace {
// A flat floor at 0, no walls, no water.
struct Ground : Surroundings {
  bool floor(V3 from,float depth,Floor& out) override { if(from.z<0 || from.z-depth>0)return false;out={0,{0,0,1}};return true; }
  Wall wall(V3,V3) override { return {}; }
  bool water(V3) override { return false; }
};
std::vector<Plane> box(V3 half) { return {{{1,0,0},half.x},{{-1,0,0},half.x},{{0,1,0},half.y},{{0,-1,0},half.y},{{0,0,1},half.z},{{0,0,-1},half.z}}; }
struct Thing {
  V3 half,at,velocity;std::vector<Plane> planes;std::uint32_t thing=9;bool foot=false;unsigned frame=0;
  Thing(V3 h,V3 p):half(h),at(p),planes(box(h)) {}
  Solid now() const { Solid s;s.key=3;s.position=at;s.velocity=velocity;s.planes=planes;s.mass=40;s.thing=thing;s.foot=foot;s.lo=at-half;s.hi=at+half;s.frame=frame;return s; }
};
void rain(Grains& g,unsigned count,V3 middle,float wide,float deep) {
  for(unsigned i=0;i<count;++i)g.add({{middle.x+((i*37)%101/101.0f-.5f)*wide,middle.y+((i*61)%103/103.0f-.5f)*deep,middle.z+i%9},{(i%5)*6.0f-12,(i%7)*5.0f-15,-30},.14f+(i%5)*.03f});
}
// What a client of Source keeps: the meshes of each key as they came, and where they are.
struct Quad { V3 c[4],n;unsigned look=0; };
struct Shown { std::vector<std::vector<Quad>> meshes;std::array<float,12> place{1,0,0,0,0,1,0,0,0,0,1,0};bool placed=false; };
struct Client {
  std::map<std::uint64_t,Shown> floors,loads,plates,edges;std::vector<Quad> moving;
  std::pair<unsigned,std::uint64_t> coming{};std::vector<Quad> staged,streaming; // of one mesh at a time, as debris_grains.lua keeps the parts
  unsigned quads=0,meshes=0,most=0,wholes=0,meshes_a_picture=100000;std::set<std::uint64_t> told;double clock=0;unsigned most_moving=0,sheets=0,widest=0;float origins=0;
  static unsigned word(const std::uint8_t* p) { return p[0]|(unsigned(p[1])<<8); }
  static std::vector<Quad> read(const SourceMesh& m) {
    const std::size_t size=m.kind==SourceMesh::Web?32:28;REQUIRE(m.quads.size()%size==0);std::vector<Quad> out(m.quads.size()/size);
    for(std::size_t i=0;i<out.size();++i) {
      const auto* b=m.quads.data()+i*size;auto& q=out[i];auto n=[&](std::size_t k) { return m.unit*(static_cast<float>(word(b+k*2))-32768); };
      if(m.kind==SourceMesh::Web) { for(std::size_t k=0;k<4;++k)q.c[k]={n(k*4),n(k*4+1),0};q.n={0,0,1};continue; }
      for(std::size_t k=0;k<4;++k)q.c[k]=m.origin+V3{n(k*3),n(k*3+1),n(k*3+2)};
      q.n=V3{(b[24]-128)/127.0f,(b[25]-128)/127.0f,(b[26]-128)/127.0f};q.look=b[27];CHECK(q.look<24);CHECK(std::abs(q.n.length()-1)<.02f);
      for(const auto& c:q.c)CHECK((c-m.origin).length()<=m.reach+.02f);
    }
    return out;
  }
  // One picture: what is to be told by now, no more than so many quads. Answers what the plan did.
  template<class W> float picture(W& w,V3 eye,V3 ahead={1,0,0},unsigned budget=1000,unsigned stream=600) {
    clock+=1.0/60;const float wait=w.source_plan(eye,ahead,clock,stream);unsigned left=budget,used=0;SourceMesh m;const unsigned from=meshes;
    while(left && meshes-from<meshes_a_picture && next(w,m,left)) {
      const auto got=read(m);const auto n=static_cast<unsigned>(got.size());used+=n;quads+=n;++meshes;
      // The origin of a mesh is where it is lit from: at one of its own grains, not in a wall or a floor.
      const auto lit=[&](const std::vector<Quad>& all) { float far=1e9f;for(const auto& q:all)far=std::min(far,((q.c[0]+q.c[1]+q.c[2]+q.c[3])*.25f-m.origin).length());if(!all.empty())origins=std::max(origins,far); };
      if(m.kind==SourceMesh::Moving)lit(got);
      if(m.kind==SourceMesh::Moving) { streaming.insert(streaming.end(),got.begin(),got.end());if(m.last) { moving.swap(streaming);streaming.clear();most_moving=std::max(most_moving,static_cast<unsigned>(moving.size())); } }
      else {
        CHECK(m.kind!=SourceMesh::Floor || n<=left);told.insert(m.key);
        const bool sheet=m.kind==SourceMesh::Web || m.kind==SourceMesh::Edge;std::vector<Quad> alone;auto& part=sheet?alone:staged;
        if(sheet) { CHECK(m.last);CHECK((n<=left || n<40));if(n) { ++sheets;widest=std::max(widest,n); } } else { CHECK((!coming.first || coming==std::pair<unsigned,std::uint64_t>{m.kind,m.key}));coming=m.last?std::pair<unsigned,std::uint64_t>{}:std::pair<unsigned,std::uint64_t>{m.kind,m.key}; }
        part.insert(part.end(),got.begin(),got.end());
        if(m.last && m.kind==SourceMesh::Floor)lit(part);
        if(m.last) {
          auto& all=m.kind==SourceMesh::Floor?floors:m.kind==SourceMesh::Load?loads:m.kind==SourceMesh::Web?plates:edges;
          if(part.empty()) { all.erase(m.key);if(m.kind==SourceMesh::Web)edges.erase(m.key); }
          else { auto& s=all[m.key];if(m.whole)s.meshes.clear(),++wholes;s.meshes.push_back(part); }
          part.clear();
        }
      }
      left-=std::min(left,n);
    }
    most=std::max(most,used);places(w);return wait;
  }
  static bool next(World& w,SourceMesh& m,unsigned left) { return w.source_mesh(m,left); }
  static bool next(Grains& g,SourceMesh& m,unsigned left) { return g.source_moving(m) || g.source_still(m,left,false) || g.source_still(m,left,true); }
  void place(std::map<std::uint64_t,Shown>& all,const std::vector<Grains::Placed>& now) { for(const auto& p:now) { REQUIRE(all.contains(p.key));auto& s=all[p.key];s.place=p.place;s.placed=true; } }
  void places(Grains& g) { std::vector<Grains::Placed> now;g.source_places(now);place(loads,now); }
  void places(World& w) {
    std::vector<Grains::Placed> flat,things;w.source_places(flat,things);
    place(plates,flat);place(loads,things);
  }
  // Where the dice are that one sees: three sides each, the last of them the one that looks up, or towards the eye.
  static void dice_of(const std::vector<Quad>& m,std::vector<V3>& out) {
    REQUIRE(m.size()%3==0);for(std::size_t i=2;i<m.size();i+=3)out.push_back((m[i].c[0]+m[i].c[1]+m[i].c[2]+m[i].c[3])*.25f);
  }
  std::vector<V3> dice() const { std::vector<V3> out;for(const auto& [k,s]:floors)for(const auto& m:s.meshes)dice_of(m,out);return out; }
  // The middles of all plates that one sees now, each web's own: the first corner of its quads. A mesh without a place is not drawn.
  std::vector<std::pair<V3,std::uint64_t>> middles() const {
    std::vector<std::pair<V3,std::uint64_t>> out;
    for(const auto& [k,s]:plates)if(s.placed)for(const auto& m:s.meshes) {
      V3 last{1e9f,0,0};for(const auto& q:m)if((q.c[0]-last).length()>1e-4f) { last=q.c[0];const auto& p=s.place;out.push_back({{p[0]*last.x+p[1]*last.y+p[3],p[4]*last.x+p[5]*last.y+p[7],p[8]*last.x+p[9]*last.y+p[11]},k}); }
    }
    return out;
  }
  // Of these places those that no side is near: a die that nobody sees.
  unsigned unseen(const std::vector<V3>& places,float reach) const {
    std::vector<V3> all;const auto put=[&](const std::vector<Quad>& m) { for(const auto& q:m)all.push_back((q.c[0]+q.c[1]+q.c[2]+q.c[3])*.25f); };
    for(const auto& [k,s]:floors)for(const auto& m:s.meshes)put(m);put(moving);std::sort(all.begin(),all.end(),[](V3 a,V3 b) { return a.x<b.x; });
    unsigned n=0;for(const auto& p:places) {
      bool there=false;for(auto i=std::lower_bound(all.begin(),all.end(),p.x-reach,[](V3 a,float x) { return a.x<x; });!there && i!=all.end() && i->x<=p.x+reach;++i)there=(*i-p).length()<reach;
      n+=!there;
    }
    return n;
  }
  std::size_t sides() const { std::size_t n=0;for(const auto& [k,s]:floors)for(const auto& m:s.meshes)n+=m.size();return n; }
};
// Whether each of these places has a die of the others within reach, and none is left over.
bool same(std::vector<V3> places,const std::vector<V3>& dice,float reach=.5f) {
  if(places.size()!=dice.size()) { std::printf("%zu lie, %zu are seen\n",places.size(),dice.size());return false; }
  for(const auto& d:dice) {
    std::size_t best=0;float far=1e9f;for(std::size_t i=0;i<places.size();++i)if(const float l=(places[i]-d).length();l<far) { far=l;best=i; }
    if(far>reach) { std::printf("one is seen %.2f from any that lies\n",far);return false; }
    places[best]=places.back();places.pop_back();
  }
  return true;
}
// The world of the grains with the path tracer's own lists beside Source's, as the game has them.
struct Scene {
  bool plans=false; // the next plan is worked out at the end of a step, as in the game
  Grains g;Ground ground;std::vector<Thing> things;std::vector<Grains::Square> squares;std::vector<Grains::Load> loads;GrainMesh traced;
  void step(float dt=1.0f/60) { std::vector<Solid> all;for(const auto& t:things)all.push_back(t.now());g.step(dt,ground,all);g.draw(squares,traced);g.draw_loads(loads,traced);if(plans)g.source_prepare(dt); }
  void run(int steps) { while(steps--)step(); }
};
}

TEST_CASE("Source is told once of what lies and nothing while nothing changes wherever one goes") {
  Scene s;s.g.set_life(0);rain(s.g,2400,{0,0,20},60,30);s.run(60*6);REQUIRE(s.g.lying()==2400);
  CHECK(s.g.source_plan({0,0,60},{1,0,0},0,600)<0); // nobody looks: nothing is kept
  // Whoever comes from the path tracer sees all of them within a few pictures, one side of each, and then the other two.
  s.g.source_open();Client c;int pictures=0,all=0;while(c.picture(s.g,{0,-90,60})>=0 && ++pictures<600)if(!all && !c.unseen(s.g.places(),.5f))all=pictures;
  std::printf("2,400 dice told to Source: all to be seen after %d pictures, %d pictures, %u meshes, %u quads, at most %u in one\n",all,pictures,c.meshes,c.quads,c.most);
  CHECK(all>0 && all<=4);CHECK(c.quads<=2400*4);CHECK(c.quads>2400*2);CHECK(c.most<=1000);CHECK(c.moving.empty());CHECK(pictures<=12);
  CHECK(c.meshes<60);
  // The world goes on, and the eye goes far and near: not one call more, and the counter stands still.
  const auto changes=s.g.changes();const auto quads=c.quads;
  for(int i=0;i<900;++i) { s.step();CHECK(s.g.changes()==changes);if(i%60==0)CHECK(c.picture(s.g,{i*3.0f,0,60})<0); }
  CHECK(c.quads==quads);
  // Buried ones are left out, all others are there, each with three sides.
  const auto seen=c.dice();CHECK(seen.size()>2300);CHECK(seen.size()<=2400);
}
TEST_CASE("Source is told of new glass alone and the squares beside it keep their meshes") {
  Scene s;s.g.set_life(0);rain(s.g,700,{8,8,12},120,60);s.run(60*6);s.g.source_open();Client c;for(int i=0;i<200 && c.picture(s.g,{0,-90,60})>=0;++i) {}
  const auto before=c.floors.size();c.told.clear();c.quads=0;unsigned layers=0;
  rain(s.g,400,{600,8,30},60,40);for(int i=0;i<60*6;++i) { s.step();c.picture(s.g,{0,-90,60});for(const auto& [k,f]:c.floors)layers=std::max(layers,static_cast<unsigned>(f.meshes.size())); }
  for(int i=0;i<200 && c.picture(s.g,{0,-90,60})>=0;++i) {}
  for(const auto k:c.told)CHECK(c.floors.contains(k));
  std::printf("400 more dice: %zu squares told beside %zu that were left alone, %u quads, at most %u layers\n",c.told.size(),before,c.quads,layers);
  CHECK(c.floors.size()==before+c.told.size());CHECK(s.g.lying()==1100);CHECK(layers>1);CHECK(layers<=6);CHECK(c.moving.empty());
  CHECK(same(s.g.places(),c.dice()));
}
TEST_CASE("Source sees dice where they are while a foot goes through them and no picture costs more than its share") {
  Scene s;s.g.set_life(0);rain(s.g,3000,{0,0,15},90,40);s.run(60*6);s.g.source_open();Client c;for(int i=0;i<300 && c.picture(s.g,{0,-90,60})>=0;++i) {}
  Thing foot({5.2f,2.3f,2},{-60,0,1.5f});foot.thing=0;foot.foot=true;foot.velocity={200,0,0};s.things.push_back(foot);c.most=0;c.quads=0;
  for(int i=0;i<40;++i) { s.things[0].at=s.things[0].at+V3{200.0f/60,0,0};s.step();c.picture(s.g,{0,-90,60},{0,1,0}); }
  s.things.clear();const auto during=c.quads;
  for(int i=0;i<60*6;++i) { s.step();c.picture(s.g,{0,-90,60},{0,1,0}); }
  std::printf("a foot through 3,000 dice: %u quads in 40 pictures, at most %u in one, %u of them moving\n",during,c.most,c.most_moving);
  CHECK(c.origins<1);CHECK(c.most<=1000);CHECK(c.most_moving<=600);CHECK(c.most_moving>40);CHECK(during>200);CHECK(c.moving.empty());CHECK(s.g.lying()==3000);
  std::size_t buried=0;const auto all=s.g.places();const auto seen=c.dice();buried=all.size()-seen.size();CHECK(buried<60);
  for(const auto& d:seen) { float far=1e9f;for(const auto& p:all)far=std::min(far,(p-d).length());CHECK(far<.5f); }
}
TEST_CASE("Source has a die that comes to rest in the mesh of its square before it leaves the one that moves") {
  // As they come down one after the other every die is to be seen at any time: among those that move, or in a square. Also when there is so little room that most squares go
  // over in parts, and as long as nobody sees a new mesh what is new in it is still among those that move.
  for(const auto [budget,stream]:{std::pair{1000u,600u},{120u,90u}}) {
    Scene s;s.g.set_life(0);s.g.source_open();Client c;unsigned missing=0,pictures=0,parts=0;
    for(int i=0;i<600;++i) {
      if(i<150 && i%3==0)rain(s.g,4,{(i%40)*1.0f,(i%7)*3.0f,30},12,12);
      s.step();c.picture(s.g,{0,-60,40},{0,1,0},budget,stream);if(!s.g.lying())continue;
      ++pictures;parts+=c.coming.first!=0;missing+=c.unseen(s.g.places(),.5f);
    }
    std::printf("200 dice one after another, %u quads a picture: %u of them missing in %u pictures, %u with a mesh half told\n",budget,missing,pictures,parts);CHECK(missing==0);if(budget<1000)CHECK(parts>5);
  }
}
namespace {
// Dice that hang in the air where they were put, and which of them a picture shows: one side of a die is nearer to its middle than to any other's.
struct Floating : Scene {
  std::vector<V3> at;Floating() { g.set_life(0);g.set_gravity(0);g.source_open(); }
  void put(unsigned n,V3 middle) { for(unsigned i=0;i<n;++i) { const auto k=static_cast<int>(at.size());at.push_back(middle+V3{(k%25-12)*3.0f,(k/25%10-5)*3.0f,(k/250%12)*3.0f});g.add({at.back(),{},.2f}); } }
  std::set<unsigned> shown(const Client& c) const {
    std::set<unsigned> out;for(const auto& q:c.moving) { const V3 m=(q.c[0]+q.c[1]+q.c[2]+q.c[3])*.25f;unsigned best=0;for(unsigned i=1;i<at.size();++i)if((at[i]-m).length()<(at[best]-m).length())best=i;out.insert(best); }
    return out;
  }
};
}
TEST_CASE("Source goes on seeing a die that it sees fly however many others come and whatever else is to be told") {
  Floating s;s.put(900,{0,0,100});Client c;const V3 eye{0,-160,110};
  s.step();c.picture(s.g,eye,{0,1,0});auto before=s.shown(c);CHECK(before.size()==600);unsigned gone=0;
  for(int i=0;i<30;++i) { s.put(40,{0,0,100});s.step();c.picture(s.g,eye,{0,1,0});const auto now=s.shown(c);CHECK(now.size()==600);for(const auto k:before)gone+=!now.contains(k);before=now; }
  std::printf("1,200 more beside 900 that fly: %u times one of the 600 that were seen was gone\n",gone);CHECK(gone==0);
  // A row of panes wants three quarters of a picture: that is given at once, and what flies has it back little by little, not a hundred at a time.
  std::vector<std::size_t> sizes;SourceMesh m;double now=100;
  for(int i=0;i<60;++i) { s.step();s.g.source_plan(eye,{0,1,0},now+=1.0/60,600,i<3?250u:~0u);std::size_t n=0;while(s.g.source_moving(m))n+=m.quads.size()/28;sizes.push_back(n); }
  CHECK(sizes[0]==250);CHECK(sizes[2]==250);CHECK(sizes.back()==600);for(std::size_t i=3;i<sizes.size();++i)CHECK(sizes[i]>=sizes[i-1] && sizes[i]-sizes[i-1]<=25);
  CHECK(sizes[12]<600);CHECK(sizes[30]==600);
  // As long as there is room for it each has the three sides that one sees.
  Floating few;few.put(150,{0,0,100});Client f;few.step();f.picture(few.g,eye,{0,1,0});CHECK(f.moving.size()==450);
  // Whoever turns to other glass, nearer than this, sees that.
  s.put(200,{0,-300,110});s.step();c.picture(s.g,{0,-360,110},{0,1,0});unsigned near=0;for(const auto k:s.shown(c))near+=k>=s.at.size()-200;std::printf("%u of 200 that are five times as near\n",near);CHECK(near>180);
}
TEST_CASE("Source goes on seeing a die that comes to rest or is pushed off its place while there is room for few") {
  // As six hundred come to rest others that nobody sees yet fly over them, no farther away: what one saw come down one sees lie.
  Floating two;two.g.set_gravity(600);two.put(600,{0,0,1});Client d;const V3 high{0,-100,40};two.step();d.picture(two.g,high,{0,1,0},600);two.put(600,{0,0,79});unsigned gone=0;
  for(int i=0;i<24;++i) { two.step();d.picture(two.g,high,{0,1,0},600);gone+=d.unseen(two.g.places(),.5f); }
  std::printf("%u lie already, and %u times one of them was not to be seen\n",two.g.lying(),gone);CHECK(two.g.lying()>300);CHECK(gone<=5);
  // Six hundred lie down, and there is no room to tell of their squares: they stay among those that move, also when nearer ones fly by.
  Floating s;s.g.set_gravity(600);s.put(600,{0,0,1});Client c;const V3 eye{0,-100,40};for(int i=0;i<600 && s.g.awake()>5;++i) { s.step();c.picture(s.g,eye,{0,1,0},600); }
  REQUIRE(s.g.lying()>=590);CHECK(c.floors.empty());CHECK(c.unseen(s.g.places(),.5f)==0);s.g.set_gravity(0);
  s.put(300,{0,-60,40});for(int i=0;i<3;++i) { s.step();c.picture(s.g,eye,{0,1,0},600); }
  const auto lost=c.unseen(s.g.places(),.5f);std::printf("%u of 600 that lie are lost from sight beside 300 that fly nearer\n",lost);CHECK(lost<=5);
  // Told, they leave room for those; and what a blast throws up from its place, where everybody saw it, is seen fly before others that nobody has seen yet.
  for(int i=0;i<60;++i) { s.step();c.picture(s.g,eye,{0,1,0}); }CHECK(c.unseen(s.g.places(),.5f)==0);
  s.put(900,{0,30,60});for(int i=0;i<3;++i) { s.step();c.picture(s.g,eye,{0,1,0}); }const auto lay=s.g.lying();
  s.g.blast({0,0,0},30,60);for(int i=0;i<2;++i) { s.step();c.picture(s.g,eye,{0,1,0}); }const auto up=lay-s.g.lying();REQUIRE(up>40);
  std::vector<V3> low;for(const auto& q:c.moving)if(const V3 m=q.c[0];m.z<12)low.push_back(m);std::printf("%u thrown up, %zu sides of them are seen at once\n",up,low.size());CHECK(low.size()*2>up);
}
TEST_CASE("Source is told that nothing moves any more whichever of the plans says so") {
  // Above sixty pictures a second most plans are for a picture that does not ask for what moves: the one that says that nothing does may be one of these.
  unsigned left=0;
  for(unsigned k=0;k<30;++k) {
    Scene s;s.plans=true;s.g.set_life(0);s.g.source_open();Client c;for(unsigned i=0;i<12+k;++i)s.g.add({{(i%5)*2.0f,(i%3)*2.0f,6.0f+i%4},{0,0,-30},.2f});
    double slot=0,again=-1;std::uint32_t seen=~0u;
    for(int i=0;i<144*6;++i) { // as debris_grains.lua goes about it (Tell)
      const double now=1+i/144.0;if(s.g.busy())s.step(1/144.0f);if(s.g.changes()==seen && !(again>=0 && now>=again))continue;
      const bool due=now>=slot-.002;if(due)slot=std::max(now,slot)+1/60.0;seen=s.g.changes();c.clock=now-1.0/60;const float wait=c.picture(s.g,{0,-60,40},{0,1,0},1000,due?600:0);again=wait>=0?now+wait:-1;
    }
    REQUIRE(s.g.awake()==0);left+=!c.moving.empty();
  }
  std::printf("after %u of 30 falls the mesh of what moves is left for good\n",left);CHECK(left==0);
  // The same, and before a picture asks again something begins to fly so far away that nobody sees it.
  Scene s;s.plans=true;s.g.set_life(0);s.g.source_open();Client c;for(unsigned i=0;i<20;++i)s.g.add({{(i%5)*2.0f,(i%4)*2.0f,6.0f+i%4},{0,0,-30},.2f});
  int steps=0;while((s.g.awake() || !s.g.lying()) && ++steps<600) { s.step();c.picture(s.g,{0,-60,40},{0,1,0},1000,s.g.awake()?600:0); }CHECK(!c.moving.empty());
  for(int i=0;i<30;++i) { if(i%10==0)s.g.add({{6000,0,900},{},.2f});s.step();c.picture(s.g,{0,-60,40},{0,1,0}); }CHECK(s.g.awake()>0);CHECK(c.moving.empty());
}
TEST_CASE("Source takes what lies on a lift along without a mesh more and never under its floor") {
  Scene s;s.g.set_life(0);s.things.emplace_back(V3{40,40,3},V3{0,0,3});rain(s.g,500,{0,0,30},60,60);s.run(60*8);const auto on=s.g.carried();REQUIRE(on>470);
  s.g.source_open();Client c;for(int i=0;i<200 && c.picture(s.g,{0,-90,60})>=0;++i) {}
  REQUIRE(c.loads.size()==1);CHECK(c.loads.begin()->first==9);auto& load=c.loads.begin()->second;CHECK(load.placed);CHECK(load.meshes.size()==1);CHECK(load.meshes[0].size()==on*3);CHECK(load.place[11]==3);
  const auto quads=c.quads;auto& lift=s.things[0];
  for(int i=0;i<140;++i) {
    const float v=std::min(100.0f,(i+1)*5.0f);lift.velocity={0,0,v};lift.at.z+=v/60;s.step();c.picture(s.g,{0,-90,60});
    CHECK(std::abs(load.place[11]-(lift.at.z+std::min(4.0f,v/60)))<.01f); // where it will be in the picture that is drawn next
  }
  CHECK(c.quads==quads);CHECK(s.g.carried()==on); // nothing but its place was told
  // It is told in another frame than before: the place goes with the mesh that was made in it.
  for(int i=100;i>=0;i-=5) { lift.velocity={0,0,static_cast<float>(i)};lift.at.z+=i/60.0f;s.step();c.picture(s.g,{0,-90,60}); }
  const auto top=[&] { REQUIRE(load.meshes.size()==1);float high=-1e9f;for(const auto& q:load.meshes[0])high=std::max(high,q.c[0].z+load.place[11]);return high; };
  const float high=top();CHECK(high>lift.at.z+3);
  lift.at=lift.at+V3{0,0,-20};for(auto& p:lift.planes)p.distance+=p.normal.dot({0,0,20});lift.frame=1;
  for(int i=0;i<30;++i) { s.step();c.picture(s.g,{0,-90,60});CHECK(std::abs(top()-high)<.05f); } // though it goes over in two parts
  CHECK(load.place[11]==lift.at.z);
  // It goes: what lay there falls and is told on the floor, and the thing has nothing any more.
  s.g.lost(9);s.things.clear();for(int i=0;i<60*7;++i) { s.step();c.picture(s.g,{0,-90,60}); }CHECK(c.loads.empty());CHECK(s.g.lying()==500);CHECK(c.dice().size()>470);
}
TEST_CASE("Source is told when nothing is left and starts anew when it is opened or cleared") {
  Scene s;s.g.set_life(4);rain(s.g,300,{0,0,20},60,60);s.g.source_open();Client c;
  for(int i=0;i<60*3;++i) { s.step();c.picture(s.g,{0,-90,60}); }CHECK(!c.floors.empty());
  for(int i=0;i<60*9;++i) { s.step();c.picture(s.g,{0,-90,60}); }CHECK(s.g.lying()==0);CHECK(c.floors.empty());CHECK(c.moving.empty());
  s.g.set_life(0);rain(s.g,300,{0,0,20},60,60);for(int i=0;i<60*6;++i) { s.step();c.picture(s.g,{0,-90,60}); }const auto all=c.dice().size();CHECK(all>280);
  s.g.source_close();CHECK(c.picture(s.g,{0,-90,60})<0);s.g.source_open();Client again;for(int i=0;i<100 && again.picture(s.g,{0,-90,60})>=0;++i) {}CHECK(again.dice().size()==all);
  s.g.clear();Client after;after.picture(s.g,{0,-90,60});CHECK(after.meshes==0);rain(s.g,100,{0,0,20},60,60);for(int i=0;i<60*6;++i) { s.step();after.picture(s.g,{0,-90,60}); }CHECK(after.dice().size()>90);
}
TEST_CASE("Source is told that a square is empty only when no other mesh is on its way in parts") {
  // Two heaps, one of them larger than a picture's share: while that one goes over the other one is taken away.
  Scene s;s.g.set_life(0);rain(s.g,1500,{8,8,14},12,12);s.run(60*6);s.things.emplace_back(V3{8,8,4},V3{300,0,4});rain(s.g,60,{300,0,12},6,6);s.run(60*6);REQUIRE(s.g.carried()>40);
  s.g.source_open();Client c;for(int i=0;i<300 && c.picture(s.g,{0,-90,60},{1,0,0},200)>=0;++i) {}REQUIRE(c.loads.size()==1);
  rain(s.g,500,{8,8,20},10,10);s.run(60*6);bool between=false;
  for(int i=0;i<300;++i) {
    if(!between && c.coming.first) { s.g.lost(9);s.things.clear();between=true; }
    s.step();if(c.picture(s.g,{0,-90,60},{1,0,0},200)<0 && between)break;
  }
  CHECK(between);CHECK(c.loads.empty());CHECK(!c.coming.first);CHECK(c.dice().size()>1500);
  std::vector<V3> all=s.g.places();for(const auto& d:c.dice()) { float far=1e9f;for(const auto& p:all)far=std::min(far,(p-d).length());CHECK(far<.5f); }
}
TEST_CASE("Source and the path tracer are told of the same grains and neither takes anything from the other") {
  Scene with,without;for(auto* s:{&with,&without}) { s->g.set_life(0);rain(s->g,900,{0,0,20},70,50);s->things.emplace_back(V3{10,10,10},V3{20,0,10}); }
  with.g.source_open();Client c;
  const auto alike=[](const GrainMesh& a,const GrainMesh& b) { // corner for corner
    return a.vertices.size()==b.vertices.size() && (a.vertices.empty() || !std::memcmp(a.vertices.data(),b.vertices.data(),a.vertices.size()*sizeof(GrainVertex))) && a.indices==b.indices && a.clear_ones==b.clear_ones && a.thin_ones==b.thin_ones;
  };
  for(int i=0;i<60*14;++i) {
    if(i==60*6)for(auto* s:{&with,&without})s->g.strike({0,-60,40},{0,0,.3f},8,300); // (what lies is made anew then)
    with.step();without.step();c.picture(with.g,{0,-90,60});
    REQUIRE(with.squares.size()==without.squares.size());REQUIRE(with.loads.size()==without.loads.size());CHECK(alike(with.traced,without.traced));
    for(std::size_t k=0;k<with.squares.size();++k) { CHECK(with.squares[k].key==without.squares[k].key);CHECK(alike(with.squares[k].mesh,without.squares[k].mesh)); }
    for(std::size_t k=0;k<with.loads.size();++k) { CHECK(with.loads[k].place==without.loads[k].place);CHECK(alike(with.loads[k].mesh,without.loads[k].mesh)); }
  }
  CHECK(with.g.lying()==900);CHECK(!with.g.busy());CHECK(!without.g.busy());
}
TEST_CASE("Source reads the numbers of a mesh as they are written") {
  // The same bytes are read by tools/tests/glass_debris_harness.lua (mode source): a side of a die, look 6, and a quad of a web.
  SourceMesh m;m.kind=SourceMesh::Floor;m.origin={100,-200,8};
  m.quad({{100.5f,-200,8.25f},{101,-200,8.25f},{101,-199.5f,8.25f},{100.5f,-199.5f,8}},{0,-.6f,.8f},6);
  const std::uint8_t die[]{64,128,0,128,32,128,128,128,0,128,32,128,128,128,64,128,32,128,64,128,64,128,0,128,128,52,230,6};
  REQUIRE(m.quads.size()==28);CHECK(std::equal(m.quads.begin(),m.quads.end(),die));CHECK(m.reach>1.2f && m.reach<1.8f);
  SourceMesh web;web.kind=SourceMesh::Web;web.web({{0,0,.5f,.25f},{-2,1,0,0},{3,.5f,-1,2},{200,-200,1.5f,-.125f}});
  const std::uint8_t sheet[]{0,128,0,128,0,132,0,130,0,127,128,128,0,128,0,128,128,129,64,128,0,120,0,144,0,228,0,28,0,140,0,127};
  REQUIRE(web.quads.size()==32);CHECK(std::equal(web.quads.begin(),web.quads.end(),sheet));
  // Where a thing is: a quarter turn, at (200, -50.25, 30.5).
  std::vector<std::uint8_t> where;Grains::Placed{0x01020304,{0,-1,0,200,1,0,0,-50.25f,0,0,1,30.5f}}.pack(where);
  const std::uint8_t placed[]{4,3,2,1,0,50,0,128,112,243,255,127,160,7,0,128,0,128,1,0,0,128,255,255,0,128,0,128,0,128,0,128,255,255};
  REQUIRE(where.size()==34);CHECK(std::equal(where.begin(),where.end(),placed));
}
namespace {
SheetInfo pane(V3 origin,std::uint32_t seed) {
  SheetInfo info;info.outline={{-60,-66},{60,-66},{60,66},{-60,66}};info.origin=origin;info.angles={0,0,90};info.dice=6000;info.seed=seed;
  info.blow.at={0,-20};info.blow.push={0,0,-1};info.blow.speed=420;info.blow.parts[0]={0,-20,9};info.blow.count=1;return info;
}
}
TEST_CASE("Source sees every plate of a pane that comes down once and in its place however far it is and however few meshes a picture has time for") {
  for(const auto [far,meshes]:{std::pair{80.0f,1000u},{1700.0f,1000u},{80.0f,9u}}) {
    World w(512);w.load_map(fixture::room());w.finish();w.grains_offline();w.grains_view({0,0,60},0,20000,1);w.source_view(true);Client c;const V3 eye{0,-far,54};
    // (The room is 1,024 units wide each way: an eye beyond it is as good.)
    REQUIRE(w.sheet(pane({0,0,66.6f},5)));std::map<std::uint64_t,std::array<float,12>> traced;unsigned late=0,shown=0,twice=0,left=0,gone=0;std::size_t most=0;
    std::vector<Grains::Square> squares;GrainMesh moving;c.meshes_a_picture=meshes;
    for(int i=0;i<330;++i) {
      w.step(1.0/60);w.grains_shown(squares,moving);c.picture(w,eye,{0,1,0},1000,600);
      for(const auto& p:w.take_plates())if(p.gone)traced.erase(p.key);else traced[p.key]=p.place;
      most=std::max(most,traced.size());auto seen=c.middles();
      for(const auto& [k,p]:traced) { // the path tracer has it there: so has Source, and no second time
        const V3 where{p[3],p[7],p[11]};unsigned n=0,about=0;for(auto& [at,key]:seen)if((at-where).length()<9) { ++about;if((at-where).length()<.06f) { ++n;at.x+=1e6f; } }
        if(i>=3) { ++shown;late+=!n;twice+=n>1;gone+=!about; }
      }
      if(i>=3)for(const auto& [at,key]:seen)left+=at.x<1e5f; // seen where there is none
      if(far>500)CHECK(c.edges.empty());else if(i==30 && meshes>100)CHECK(c.edges.size()>20);
      // The plates of one pane do not cost the dice their picture: all that fly are to be seen as long as there is room for them.
      if(const auto fly=w.stats().grains_awake;i>0 && meshes>100 && far<500 && fly<=600)CHECK(c.moving.size()>=fly);
    }
    std::printf("a pane %.0f units away, %u meshes a picture: %zu plates, of %u to be seen from the third picture on %u are not where they are, %u far from there or not at all, %u twice, %u where none is; %u meshes, %u quads at most in one, %u in a picture\n",
      far,meshes,most,shown,late,gone,twice,left,c.sheets,c.widest,c.most);
    CHECK(most>150);CHECK(twice==0);if(meshes>100) { CHECK(late==0);CHECK(left==0); } else CHECK(gone<shown/5);
    CHECK(c.widest<=110);CHECK(c.plates.empty());CHECK(c.edges.empty());CHECK(c.most<=1000+40);CHECK(c.sides()>6000);
  }
}
TEST_CASE("Source has nothing left of a sheet that has gone however little time there was to tell of it") {
  // rest: up to that step nothing is asked for from the fourth on, as after a mesh that could not be begun.
  for(const auto [meshes,rest]:{std::pair{2u,0},{1000u,0},{4u,60}}) { unsigned any=0;for(unsigned seed=1;seed<=4;++seed) {
    World w(512);w.load_map(fixture::room());w.finish();w.grains_offline();w.grains_view({0,0,60},0,20000,1);w.source_view(true);Client c;c.meshes_a_picture=meshes;
    // A small one that stands on the floor: what was struck above falls on what still hangs below, and all of it is dice soon.
    SheetInfo info=pane({0,0,15},seed);info.outline={{-20,-15},{20,-15},{20,15},{-20,15}};info.dice=600;info.blow.at={0,14};info.blow.parts[0]={0,14,3};info.blow.push={0,-1,0};info.blow.speed=900;REQUIRE(w.sheet(info));
    std::vector<Grains::Square> squares;GrainMesh moving;bool some=false;for(int i=0;i<600;++i) { w.step(1.0/60);w.grains_shown(squares,moving);if(i<4 || i>rest)c.picture(w,{0,-90,40},{0,1,0});some=some || !c.plates.empty(); }
    any+=some;CHECK(w.plates()==0);CHECK(c.plates.empty());CHECK(c.edges.empty());CHECK(c.moving.empty());CHECK(c.dice().size()>200);
  }CHECK(any>0); }
}
TEST_CASE("Source sees what lies on a lift on its floor again when that has stopped") {
  // As debris.lua drives the world: a step only while something moves, and nothing is asked for Source while nothing has changed but when the last plan said so.
  World w(512);w.load_map(fixture::room());w.finish();w.grains_offline();w.grains_view({0,0,60},0,20000,1);w.set_interaction(true);w.set_collision_flags(31);w.source_view(true);Client c;
  SceneBody lift;lift.key=5;lift.thing=1;lift.position={0,0,30};lift.half={24,12,1.5f};lift.mass=50;
  std::vector<Grain> dice;for(int i=0;i<200;++i)dice.push_back({{(i%20)*2.0f-19,(i/20)*1.2f-6,40.0f+i%5},{0,0,-20},.2f});w.grains_add(dice);
  std::vector<Grains::Square> squares;GrainMesh moving;std::uint32_t seen=~0u;double again=-1;unsigned asked=0;
  const auto frame=[&](bool step) {
    if(w.sync_bodies({lift},1/60.0) || step) { w.step(1/60.0);w.grains_shown(squares,moving); }
    if(w.source_changes()==seen && !(again>=0 && c.clock+1/60.0>=again)) { c.clock+=1/60.0;return; }
    seen=w.source_changes();const float wait=c.picture(w,{0,-90,60});again=wait>=0?c.clock+wait:-1;++asked;
  };
  for(int i=0;i<300;++i)frame(true);REQUIRE(c.loads.size()==1);auto& load=c.loads.begin()->second;CHECK(std::abs(load.place[11]-30)<.01f);
  for(int i=0;i<60;++i) { lift.position.z+=100/60.0f;frame(false);if(i>5)CHECK(load.place[11]>lift.position.z+1); } // ahead of it, or they would sink into it (see above)
  for(int i=0;i<10;++i)frame(false);std::printf("a lift that has stopped: what lies on it is %.2f above its floor\n",load.place[11]-lift.position.z);CHECK(std::abs(load.place[11]-lift.position.z)<.02f);
  asked=0;for(int i=0;i<300;++i)frame(false);CHECK(asked<=3); // and then there is peace
  // Whoever goes to Source when it has stood for long sees the same, though the native world has not been told since that it stands.
  for(int i=0;i<30;++i) { lift.position.z+=100/60.0f;frame(false); }w.source_view(false);const auto quiet=[&](int n) { while(n--)if(w.sync_bodies({lift},1/60.0)) { w.step(1/60.0);w.grains_shown(squares,moving); } };quiet(60);
  w.source_view(true);Client late;for(int i=0;i<20;++i)late.picture(w,{0,-90,60});REQUIRE(late.loads.size()==1);CHECK(std::abs(late.loads.begin()->second.place[11]-lift.position.z)<.02f);
}
TEST_CASE("Source is told of the nearest pane first when a whole row comes down and of all of them soon") {
  World w(2048);w.load_map(fixture::room());w.finish();w.grains_offline();w.grains_view({0,0,60},0,20000,1);w.source_view(true);Client c;
  for(unsigned i=0;i<5;++i)REQUIRE(w.sheet(pane({(i-2.0f)*160,0,66.6f},50+i)));
  std::vector<Grains::Square> squares;GrainMesh moving;const V3 eye{-330,-90,60};int all=-1,near=-1;std::map<std::uint64_t,V3> traced;
  for(int i=0;i<40;++i) {
    w.step(1.0/60);w.grains_shown(squares,moving);c.picture(w,eye,{1,0,0});unsigned here=0,lacks=0,missing=0;
    for(const auto& p:w.take_plates())if(p.gone)traced.erase(p.key);else traced[p.key]={p.place[3],p.place[7],p.place[11]};
    const auto seen=c.middles();
    for(const auto& [k,p]:traced) { bool there=false;for(const auto& [at,key]:seen)there=there || (at-p).length()<.06f;missing+=!there;if(p.x<-250) { ++here;lacks+=!there; } }
    if(near<0 && i>2 && here && !lacks)near=i;
    if(all<0 && i>4 && !missing)all=i;
  }
  std::printf("five panes at once: the nearest is there after %d pictures, all of them after %d\n",near,all);CHECK(near>=0 && near<=4);CHECK(all>near+1);CHECK(all<=16);
}
TEST_CASE("Source has as many of the flying dice in the first picture of a street's glass as in the next ones") {
  // Four panes are struck at once and their dust flies at the same moment, a step before their plates hang: what those will want is kept free from the first picture on.
  World w(2048);w.load_map(fixture::room());w.finish();w.grains_offline();w.grains_view({0,0,60},0,20000,1);w.source_view(true);Client c;c.picture(w,{0,-160,64},{0,1,0});
  std::vector<Grain> dust;for(unsigned i=0;i<4;++i) { REQUIRE(w.sheet(pane({(i-1.5f)*230,0,66.6f},70+i)));for(int k=0;k<450;++k)dust.push_back({{(i-1.5f)*230+k%19-9,k%7-3.0f,40.0f+k%11},{(k%5)*30.0f-60,-200,(k%9)*10.0f},.2f}); }
  w.grains_add(dust);std::vector<Grains::Square> squares;GrainMesh moving;std::size_t before=0,drop=0,first=0;
  for(int i=0;i<40;++i) { w.step(1/144.0);w.grains_shown(squares,moving);c.picture(w,{0,-160,64},{0,1,0});const auto now=c.moving.size();if(!first)first=now;if(now<before)drop=std::max(drop,before-now);before=now; }
  std::printf("four panes at once: %zu flying dice in the first picture, never more than %zu fewer than before\n",first,drop);CHECK(first>=200);CHECK(drop<=60);
}
TEST_CASE("Source what one picture asks of the native world") {
  using clock=std::chrono::steady_clock;auto ms=[](auto d) { return std::chrono::duration<double,std::milli>(d).count(); };
  for(const unsigned count:{4500u,9400u,15000u,22000u}) {
    Scene s;s.g.set_life(0);for(unsigned put=0;put<count;put+=2500) { rain(s.g,std::min(2500u,count-put),{(put%7500)/25.0f-100,put/80.0f-100,20},120,60);s.run(150); }s.run(400);
    s.g.source_open();Client c;double most=0,all=0;int n=0;
    for(;n<900;++n) { const auto from=clock::now();const float wait=s.g.source_plan({0,-90,60},{0,1,0},n/60.0+1,600);SourceMesh m;unsigned left=1000;while(left && Client::next(s.g,m,left))left-=std::min(left,static_cast<unsigned>(m.quads.size()/28));const double took=ms(clock::now()-from);most=std::max(most,took);all+=took;if(wait<0)break; }
    Thing foot({5.2f,2.3f,2},{-160,-85,1.5f});foot.thing=0;foot.foot=true;foot.velocity={200,0,0};s.things.push_back(foot);double walk=0,worst=0;
    for(int i=0;i<90;++i) {
      s.things[0].at=s.things[0].at+V3{200.0f/60,0,0};s.step();const auto from=clock::now();s.g.source_plan({0,-90,60},{0,1,0},100+i/60.0,600);SourceMesh m;unsigned left=1000;
      while(left && Client::next(s.g,m,left))left-=std::min(left,static_cast<unsigned>(m.quads.size()/28));const double took=ms(clock::now()-from);walk+=took;worst=std::max(worst,took);
    }
    std::printf("%u dice: told anew in %d pictures, %.3f ms each, %.3f at most; a foot through them %.3f ms a picture, %.3f at most\n",s.g.lying(),n,all/std::max(1,n),most,walk/90,worst);
  }
}
