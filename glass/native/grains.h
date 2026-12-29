#pragma once
#include "geometry.h"
#include <array>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace nl::glass {
// Loose glass too small for a body of its own (ADR 0568): the dice of tempered glass, splinters, flakes. Each is a point with
// a size and a turn that falls, bounces, rolls and comes to rest; where many lie they stand on one another. Whatever moves among
// them pushes them aside, and they lie where they came to rest. Lying ones are still meshes, one for each square of floor; those
// that move are one mesh a frame, which knows where each of them was in the frame before.
// Source units, seconds; no engine, Lua or physics library in here. One thread at a time.
constexpr unsigned kMostAwake=3072,kMostLying=24576;
constexpr int kSquare=16; // units along a square of floor, and its cells of one unit

enum class GrainShape : std::uint8_t { Die, Flake };
struct Grain {
  V3 position,velocity;
  float size=.2f;          // half an edge of a die; of a flake, half its width
  GrainShape shape=GrainShape::Die;
  std::uint8_t look=1;     // which strip of the picture: 1 white, 2 green in its depth, 3 a mirror, 4 glitter
  float longer=1;          // of a flake: how much longer than wide
  float gone=0;            // powder: seconds until it is gone; 0 for what falls to the floor
};
struct Turn { // a unit quaternion
  float x=0,y=0,z=0,w=1;
  Turn operator*(const Turn& b) const {
    return {w*b.x+x*b.w+y*b.z-z*b.y,w*b.y-x*b.z+y*b.w+z*b.x,w*b.z+x*b.y-y*b.x+z*b.w,w*b.w-x*b.x-y*b.y-z*b.z};
  }
  Turn conjugated() const { return {-x,-y,-z,w}; }
  V3 operator()(V3 v) const {
    const V3 q{x,y,z};const V3 t=q.cross(v)*2;return v+t*w+q.cross(t);
  }
  Turn unit() const { const float l=1/std::sqrt(std::max(1e-12f,x*x+y*y+z*z+w*w));return {x*l,y*l,z*l,w*l}; }
  static Turn about(V3 axis,float angle) {
    const float l=axis.length();if(l<1e-6f)return {};
    const float s=std::sin(angle*.5f)/l;return {axis.x*s,axis.y*s,axis.z*s,std::cos(angle*.5f)};
  }
};
struct Floor { float z=0; V3 normal{0,0,1}; bool inside=false; }; // inside: the point itself is within something solid
struct Wall { float share=1; V3 normal; }; // how much of a way is free, and what ends it
// A convex part of something that moves among them: planes in its own frame (normal.dot(p) <= distance), turned and placed.
struct Solid {
  std::uint32_t key=0;
  V3 position,velocity,spin; // spin: radians a second
  Turn turn;
  std::span<const Plane> planes;
  V3 lo,hi;                  // its bounds in the world
  float mass=1;
  bool foot=false;           // one of somebody's soles: its strides are told as kicks, everything else ploughs
  std::uint32_t thing=0;     // a number that stays with whatever this is a part of, where grains may come to rest on it; else 0
  unsigned frame=0;          // another one when its planes are told in another frame than before
  std::uint32_t looks=0;     // what one sees of it, where that is known: grains lie on this and not on its planes, which are a guess at it
};
// What the grains ask of the world around them; answered on the thread that steps them.
struct Surroundings {
  virtual ~Surroundings()=default;
  virtual bool floor(V3 from,float depth,Floor& out)=0; // the first floor below a point
  virtual Wall wall(V3 from,V3 way)=0;
  virtual bool water(V3)=0;
  virtual bool seen(const Solid&,V3,float,Floor&) { return false; } // the first surface that one sees of a thing below a point
  virtual Wall side(const Solid&,V3,V3) { return {}; }              // and the first on a way
};
struct GrainEvent { unsigned kind=0; V3 position; float count=0,mass=0; std::uint32_t key=0; }; // 1 kick, 2 plough, 3 spray
// Laid out like the renderer's own vertex (remixapi_HardcodedVertex), whose spare bytes 48 to 59 are where a moving one was.
struct GrainVertex {
  float position[3],normal[3],texcoord[2];
  std::uint32_t color=0xffffffff,spare[3]={};
  float previous[3]={};
  std::uint32_t last=0;
};
static_assert(sizeof(GrainVertex)==64);
struct GrainMesh {
  std::vector<GrainVertex> vertices;
  std::vector<std::uint32_t> indices,clear_ones,thin_ones; // glass one sees through: dice, closed bodies; splinters, one thin sheet each
  void clear() { vertices.clear();indices.clear();clear_ones.clear();thin_ones.clear(); }
  bool empty() const { return indices.empty() && clear_ones.empty() && thin_ones.empty(); }
};

// For Source: a mesh, or a part of one, that goes through the game's mesh library (source_view.cpp). Every number is a word, the lower byte first.
// Of grains and of a plate's broken edge a quad has 28 bytes: x, y, z of its four corners, its normal (three bytes, 127 is one), and which part of the
// picture it shows (0-7 a side of a die, 8-11 a splinter, 12-23 an edge). Of a plate's web 32: x, y, u, v of its four corners.
struct SourceMesh {
  enum Kind : unsigned { Moving=1,Floor,Load,Web,Edge }; // what moves now; a square of floor; what lies on a thing, in its frame; a plate and its edge, in the plate's
  static constexpr float kPicture=1/2048.0f;             // of a web: what one is in u and v
  unsigned kind=0;std::uint64_t key=0;
  bool whole=true,last=true; // it takes the place of all that its key had, or is one more layer of it; no more follows of it. Without a corner: its key has nothing
  V3 origin;float reach=0,unit=1/128.0f; // a corner is origin + unit * (number - 32768), and lies within reach of the origin
  std::vector<std::uint8_t> quads;
  void quad(const V3 (&corners)[4],V3 normal,unsigned look); // corners in the place the origin is in
  void web(const float (&corners)[4][4]);                    // x, y from the origin; u, v
};

class Grains {
public:
  // The world's own numbers.
  void set_gravity(float units) { gravity_=units; }
  void set_life(float seconds) { life_=seconds; }     // 0 keeps them
  void set_give(float share) { give_=share; }         // how readily they give way: 1 as made, 0 not at all
  void set_most(unsigned lying);                      // at most kMostLying
  void look_from(V3 eye) { eye_=eye; }
  void add(const Grain& g);
  // A plate of glass (its corners counterclockwise in its own plane) becomes dice where it is: count of them over its face, each going on
  // with the plate's motion at its place, and flung apart by `apart` units a second.
  void shatter(std::span<const V3> corners,V3 position,Turn turn,V3 velocity,V3 spin,unsigned count,float apart,float swell=1);
  // Splinters and flakes that a shard of window glass sheds from its broken edges as it leaves.
  void shed(std::span<const V3> corners,V3 position,Turn turn,V3 velocity,V3 spin,unsigned count,float apart);
  // A bullet or a blow that ends among them (from where it came), and a blast.
  void strike(V3 from,V3 at,float radius,float speed);
  void blast(V3 origin,float radius,float speed);
  void step(float dt,Surroundings& around,std::span<const Solid> solids);
  void rest(float seconds); // nothing stirs: they only grow old
  void clear();
  unsigned awake() const { return static_cast<unsigned>(awake_.size()); }
  unsigned lying() const { return lying_; }
  // Something moves, waits to lie down for good or to be drawn: another step is wanted.
  bool busy() const { return !awake_.empty() || !blasts_.empty() || !laid_.empty() || unbaked_>0 || changed_; }
  // Something they lay on is no longer there: they fall.
  void lost(std::uint32_t thing);
  void lose_all() { for(auto& [k,b]:bearers_)b.drops=changed_=true; }
  unsigned carried() const; // how many of those that lie do so on things
  std::vector<GrainEvent> take_events();
  // As heard: that many come down there at once.
  void tell(V3 at,float count) { if(count>=1 && events_.size()<32)events_.push_back({3,at,count,0,0}); }
  // Whether any lie within reach of a box; its heaps' height at a place.
  bool near(V3 lo,V3 hi) const;
  float height(float x,float y,float z) const;
  std::pair<V3,V3> bounds() const;
  std::vector<V3> places(bool moving=false) const; // for tests: where each lies, or is on its way
  // What Source is shown (source_view.cpp): meshes of its own, told one by one, and none that has not changed. The path tracer's go on beside it.
  // Counts up with everything that one could see.
  std::uint32_t changes() const { return changes_; }
  void source_open(); // all of it is told anew; closed: nothing is kept for it
  void source_close();
  // What there is to be told by now (seconds of the caller's clock), the most urgent first, and what moves, at most so many of it (0: not asked for).
  // Answers after how many seconds there is something: 0 now, less than 0 nothing until changes() has gone on.
  float source_plan(V3 eye,V3 ahead,double now,unsigned moving,unsigned most=~0u); // most: no more of what moves while there is something larger to be told
  void source_prepare(float seconds,unsigned most=~0u);          // the same on the thread of a step, for the plan that comes after it
  bool source_moving(SourceMesh& out);                           // the next mesh of what moves
  bool source_still(SourceMesh& out,unsigned quads,bool calm);   // the next one of what lies, at most so many quads of it; calm: also those that only get better
  struct Placed {
    std::uint64_t key=0;std::array<float,12> place{}; // rows of three, the fourth its place
    // 34 bytes, every number with its lowest byte first: the key, x, y, z in 64ths of a unit (four bytes each, 2^31 is zero), the three rows of its turn
    // (words, 32768 is zero and 32767 more is one).
    void pack(std::vector<std::uint8_t>& to) const;
  };
  void source_places(std::vector<Placed>& out);                  // where the things are now that bear a mesh of Source's and have moved
  template<class F> void each(F&& square) const { // the squares where any lie: their corners
    for(const auto& [k,p]:plots_)if(!p.empty())
      square(V3{static_cast<float>(p.x*kSquare),static_cast<float>(p.y*kSquare),p.lo},V3{static_cast<float>((p.x+1)*kSquare),static_cast<float>((p.y+1)*kSquare),p.hi});
    for(const auto& [k,b]:bearers_)if(!b.rest.empty())square(b.middle()-V3{b.reach,b.reach,b.reach},b.middle()+V3{b.reach,b.reach,b.reach});
  }
  // Drawing. What has changed since the last call: squares whose still mesh is another one (empty: none is left), those that only gained
  // something first. `moving` is everything else, for this frame alone.
  struct Square { std::uint64_t key; GrainMesh mesh; bool lost; }; // key: of a square or a quarter of one
  void draw(std::vector<Square>& squares,GrainMesh& moving);
  // What lies on things: a mesh for each of them, in that thing's own frame, and where it is now: rows of three, the fourth its place.
  struct Load { std::uint32_t thing=0;bool gone=false,changed=false,lost=false;GrainMesh mesh;std::array<float,12> place{}; };
  void draw_loads(std::vector<Load>& loads,GrainMesh& moving); // after draw: adds to what moves

private:
  struct Awake {
    V3 p,v,w;
    Turn q;
    V3 seen;Turn seen_q;  // as it was drawn last
    float size=.2f,longer=1,still=0,free=0,age=0,high=.2f,gone=0,below=-1e9f; // below: the floor under it a step ago
    std::uint32_t seed=0;
    GrainShape shape=GrainShape::Die;
    std::uint8_t look=1,hops=0;
    bool fresh=true,edge=false,off=false; // edge: one runs through the four units it is in; off: over an edge, it asks for the floor under itself and not for that of its four units
    bool shown=false; // Source has it in its picture
  };
  static constexpr std::uint16_t kComing=0x8000;
  struct Rest {
    V3 p;                 // the middle
    Turn q;               // as it came to rest
    float size=.2f,longer=1,floor=0,born=0;
    std::uint32_t seed=0;
    GrainShape shape=GrainShape::Die;
    std::uint8_t look=1;
    std::uint16_t told=0; // in which view of Source's it is part of a mesh, kComing more while that one still goes over in parts; kComing alone: of none, it is shown with what moves; 0: not at all
  };
  static_assert(sizeof(Rest)==52);
  struct Quarter {
    std::vector<Rest> rest;
    unsigned baked=0;     // the first ones are in a still mesh, the others in the moving one until that is made anew
    float built=-1;
    bool lost=false,shown=false; // one of those it shows has gone; it has a mesh of its own
  };
  // A square of floor. While it lies in peace it is one mesh, or part of the one that all thinly strewn squares of sixteen share; where
  // something moves it is four, so that a step costs the corners of a quarter.
  enum class Shown : std::uint8_t { Quarters, Whole, Strewn };
  struct Plot {
    int x=0,y=0,z=0;
    std::array<Quarter,4> parts;
    std::array<float,kSquare*kSquare> heap{};
    float lo=1e9f,hi=-1e9f,stirred=-9;
    bool stacked=true;Shown shown=Shown::Quarters;
    bool own=false;std::uint32_t changes=0; // for Source: it has a mesh of its own; counts up when one comes, goes or is moved
    std::size_t count() const { return parts[0].rest.size()+parts[1].rest.size()+parts[2].rest.size()+parts[3].rest.size(); }
    bool empty() const { return parts[0].rest.empty() && parts[1].rest.empty() && parts[2].rest.empty() && parts[3].rest.empty(); }
  };
  struct Block { std::vector<std::uint64_t> plots;bool dirty=false,lost=false; };
  // Something that stands there, or moves slowly, and what lies on it: places and turns in its own frame, so that they go where it goes.
  struct Bearer {
    V3 position,velocity,spin;Turn turn;unsigned frame=0;std::uint32_t looks=0;
    V3 up,east,north,centre;float reach=0;            // what was up on it when the first came to lie there; a ball round all of them
    std::vector<Rest> rest;std::unordered_map<std::uint64_t,float> heap;
    std::size_t baked=0;float built=-9;
    bool drops=false,lost=false,shown=false,moved=true,stacked=true;
    bool went=true,ahead=false;float since=0;std::uint32_t changes=0; // for Source: it moved; it is shown ahead of where it is, since then; counts up as a square's do
    V3 middle() const { return position+turn(centre); }
    std::uint64_t cell(V3 local) const;
  };
  struct Top { float z=-1e9f;V3 normal{0,0,1};const Solid* on=nullptr; }; // the highest thing under a place
  static bool under(Surroundings& around,std::span<const Solid> solids,V3 from,float to,Top& top);
  std::array<float,12> where(const Bearer& bearer) const; // it is drawn
  void carry(float dt,std::span<const Solid> solids);
  void lie_on(Awake& g,const Solid& s,float floor,float heap);
  float height_on(const Solid& s,V3 at) const;
  Awake* wake(Bearer& bearer,std::size_t index,V3 velocity);
  void settle(Bearer& bearer);
  void rebase(Bearer& bearer,const Solid& s);
  static std::uint64_t block(const Plot& p) { return key(p.x>>2,p.y>>2,p.z); }
  struct Level { float floor=0,top=0; V3 normal{0,0,1}; bool there=false,uneven=false,inside=false; float asked=0; }; // uneven: an edge runs through its four units
  struct Wave { V3 origin; float radius=0,speed=0,born=0,reached=0; };

  static std::uint64_t key(int x,int y,int z);
  Plot& plot(int x,int y,int z);
  Plot* find(float x,float y,float z);
  const Plot* find(float x,float y,float z) const;
  Level level(float x,float y,float z,Surroundings& around);
  float random() { seed_^=seed_<<13;seed_^=seed_>>17;seed_^=seed_<<5;return static_cast<float>(seed_>>8)*(1.0f/16777216); }
  V3 anywhere() { return {random()*2-1,random()*2-1,random()*2-1}; }
  static float tall(const Rest& r);
  static float tall(GrainShape shape,float size,std::uint32_t seed);
  Awake* wake(Plot& plot,Quarter& part,std::size_t index,V3 velocity);
  void lie(Awake& g,float floor);
  void restack(Plot& plot);
  bool meet(const Solid& s,V3& p,V3& v,float size,bool fresh);
  void disturb(const Solid& s);
  bool sweep(Wave& wave);
  void age();
  void forget(Plot& plot,Quarter& part,std::size_t index);
  void bake(const Plot& plot,const Quarter& part,GrainMesh& mesh) const;
  // Every grain that lies: f(plot, part, index) for the last of a part first, so that it may take that one out; false ends it.
  template<class F> void every(Plot& p,F&& f) {
    for(auto& part:p.parts)for(std::size_t i=part.rest.size();i-->0;)if(!f(part,i))return;
  }

  std::vector<Awake> awake_,laid_; // laid: there is no room for them in the air, they lie down where they are
  std::unordered_map<std::uint64_t,Plot> plots_;
  std::unordered_map<std::uint64_t,Block> blocks_;
  std::unordered_map<std::uint32_t,Bearer> bearers_;
  std::vector<std::uint32_t> unloaded_; // things whose last grain went
  std::unordered_map<std::uint64_t,std::array<Level,3>> levels_;
  std::vector<Wave> blasts_;
  std::vector<GrainEvent> events_;
  std::vector<std::uint64_t> gone_; // squares whose last grain went
  // Source's view. Told: one of its meshes, by the key of a square (twice it), of sixteen thinly strewn ones (twice theirs and one) or of a thing.
  struct Told {
    std::uint64_t changes=0,now=0,last=0;         // what it shows, as it was told, as it is, and as it was in the plan before
    std::uint32_t seen=0,waits=0;                 // the plan it was found in; the last one in which it had to wait for a square that leaves it
    unsigned count=0,frame=0;float at=0,stirred=0; // how many it shows; told last, or found first; when it was seen to change
    int x=0,y=0,z=0;std::uint8_t layers=0;bool there=false,full=false,placed=false; // full: three sides of each; placed: of a thing, in which frame its mesh is
  };
  struct Due { std::uint64_t key=0;float score=0;bool load=false,whole=false,full=false; };
  struct Untold { Rest* grain=nullptr;const Bearer* on=nullptr; };
  float work_out(unsigned moving);
  template<class F> void squares_of(std::uint64_t key,const Told& t,F&& f);
  void tell(const Due& due);
  std::unordered_map<std::uint64_t,Told> told_squares_,told_loads_;
  std::vector<Due> due_,calm_;
  std::vector<Untold> untold_;
  std::vector<SourceMesh> stream_;std::size_t streamed_=0;bool streams_=false; // what moves; how much of it was told; whether Source has a picture of some
  std::vector<std::pair<std::uint64_t,bool>> vanished_;                        // keys that have nothing any more, and whether of things
  SourceMesh telling_;std::size_t told_=0;unsigned telling_in_=0;              // the one that goes over in parts, and in which frame of its thing
  bool stream_on_=false,prepared_=false;unsigned moving_=0;float waits_=-1;    // whether what moves is asked for; the next plan is there already
  unsigned room_=~0u;bool wide_=true;                                          // how many sides of what moves there was room for last; three of each die
  double opened_=-1;float now_=0;V3 eye_now_,ahead_now_{1,0,0};std::uint32_t plan_=0,changes_=0;std::uint16_t view_=0,views_=0; // view: 0 while Source is shown nothing
  std::uint32_t seed_=0x9e3779b9;
  float gravity_=600,life_=120,clock_=0,aged_=0,give_=1,frame_=0;
  unsigned lying_=0,most_=kMostLying,unbaked_=0,asked_=0,looked_=0;
  bool changed_=false;
  V3 eye_;
};
// The shape of a grain about its middle: the eight corners of a die, the lower four first, its six sides (the first and the last, the second and the fourth, the third
// and the fifth lie across from one another), which of the picture's eight sides of dice one of them is, and the four corners of a splinter.
void die_corners(float size,std::uint32_t seed,V3 (&corners)[8]);
constexpr unsigned kDieSides[6][4]={{4,5,6,7},{0,1,5,4},{1,2,6,5},{2,3,7,6},{3,0,4,7},{3,2,1,0}};
unsigned die_side(std::uint32_t seed,unsigned side);
void flake_corners(float size,float longer,std::uint8_t look,V3 (&corners)[4]);
// One grain's corners, for tests: appends it to a mesh. previous: where and how it was in the frame before.
void draw_grain(GrainMesh& mesh,GrainShape shape,V3 p,Turn q,float size,float longer,std::uint8_t look,std::uint32_t seed,
  const V3* before=nullptr,const Turn* before_q=nullptr,bool resting=false);
}
