#include "light_overlaps.hpp"
#include "mesh_topology.hpp"
#include <iostream>
using namespace mmd;
void check(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
// What a mask leaves of a list is kept by the list's number. Every hole gives a torn part new lists, and one of them can lie
// where one that went had been: known by its address it was taken for that one, and drew that one's triangles.
void keptByNumber(const char* file){
 using Ranges=std::vector<std::pair<int,int>>;using Known=KeptRanges<std::pair<int,int>>;
 {const std::vector<uint8_t> owner{1,1,0,1,1,1},firm{1,0,1,1,1,1};Known known;
  auto ask=[&](const DrawChunk& list,unsigned mask=0){return known.of(list.list,mask,0,12,list.triangles,0,owner,mask?std::span<const uint8_t>(firm):std::span<const uint8_t>{});};
  DrawChunk before;before.triangles={0,1,2,3};const auto* place=before.triangles.data();
  check(ask(before).ranges==Ranges{{0,6},{9,3}}&&ask(before).dropped==1&&known.size()==1,"A list is not kept");
  check(ask(before,1).ranges==Ranges{{0,3},{9,3}}&&ask(before).ranges.size()==2&&known.size()==2,"A draw's own mask is mistaken for another's");
  DrawChunk after;after.triangles.swap(before.triangles);std::copy_n(std::array<unsigned,4>{2,3,4,5}.data(),4,after.triangles.begin());
  check(after.triangles.data()==place&&after.list!=before.list,"The new list does not lie where the old one did");
  check(ask(after).ranges==Ranges{{3,9}},"A new list draws the triangles of the one before it");
  const DrawChunk moved=std::move(after);check(ask(moved).ranges==Ranges{{3,9}}&&known.size()==3,"A list that moves is worked out again");
  known.forget(before.list);check(known.size()==1&&ask(moved).ranges==Ranges{{3,9}}&&known.size()==1,"A list that went is kept, or another went with it");
  check(known.of(0,0,0,6,{},3,owner,{}).ranges==Ranges{{0,6}}&&known.of(0,0,0,6,{},1,owner,{}).ranges==Ranges{{0,3}},"Two frozen parts have one place");}
 // A part that is hit again and again: cloth laid twice, the first of each pair the light's to leave out in places.
 auto m=parse(readFile(file));constexpr unsigned Cells=700;m->vertices.resize(Cells*6);m->indices.clear();m->materials.resize(1);
 for(unsigned c=0;c<Cells;c++)for(unsigned k=0;k<6;k++){auto& v=m->vertices[c*6+k];v.position={float(c)*2+float(k%3==1),float(k%3==2),0};v.uv={v.position.x(),v.position.y()};m->indices.push_back(c*6+k);}
 m->materials[0].first=0;m->materials[0].count=Cells*6;buildLightOverlaps(*m);
 Snapshot s;s.vertices.resize(m->vertices.size());for(size_t i=0;i<s.vertices.size();i++){auto& d=s.vertices[i];const auto& p=m->vertices[i].position;d.x=p.x();d.y=p.y();d.z=i/6%3?p.z():p.z()+float(i%6/3)*.1f;d.u=p.x();d.v=p.y();}
 const auto owner=lightOverlapMask(*m,s,.001f);check(m->lightOverlaps.size()==Cells&&std::count(owner.begin(),owner.end(),0)==Cells-(Cells+2)/3,"The cloth does not lie twice");
 PartTopologyScratch scratch;Known known;std::vector<uint8_t> torn(Cells*2,0);uint32_t seed=5;auto below=[&](unsigned n){seed=seed*1664525u+1013904223u;return (seed>>8)%n;};
 size_t asked=0,most=0;
 for(int hole=0;hole<400;hole++){
  if(hole%20==0)torn.assign(torn.size(),0);for(int k=0;k<6;k++)torn[below(unsigned(torn.size()))]=1;
  std::vector<DrawChunk> lists;for(uint8_t wanted:{0,1})for(unsigned first=0;first<Cells*6;first+=1500)lists.push_back(scratch.build(*m,first,std::min(1500u,Cells*6-first),false,true,[&](unsigned t){return torn[t]==wanted;}));
  for(int frame=0;frame<3;frame++)for(const auto& list:lists){Ranges fresh;const auto count=unsigned(list.indices.size());const auto dropped=keptRanges(fresh,0,count,list.triangles,0,owner,{});
   const auto& kept=known.of(list.list,0,0,count,list.triangles,0,owner,{});check(kept.ranges==fresh&&kept.dropped==dropped,"A torn part draws the triangles it had before the last hole");asked++;}
  most=std::max(most,known.size());for(const auto& list:lists)known.forget(list.list);
 }
 check(asked==400*3*6&&most==6&&known.size()==0,"What was kept of lists that went stays");
}
int main(int argc,char** argv){try{
 check(remixLayerSeparation(0,3)==0,"Base layer moved");
 check(remixLayerSeparation(2,3)>remixLayerSeparation(1,3),"Remix layer order inverted");
 check(remixLayerSeparation(1000,1000)<=.05f,"Remix layer allowance is unbounded");
 auto m=parse(readFile(argv[1]));m->vertices.resize(6);m->indices={0,1,2,4,5,3};m->materials.resize(1);
 m->materials[0].first=0;m->materials[0].count=6;
 for(int i=0;i<6;i++){auto& v=m->vertices[i];v.position={float(i%3==1),float(i%3==2),0};v.uv[0]=v.position.x();v.uv[1]=v.position.y();}
 buildLightOverlaps(*m);check(m->lightOverlaps.size()==1,"Cyclic duplicate not detected");
 Snapshot s;s.vertices.resize(6);
 for(int i=0;i<6;i++){auto& v=m->vertices[i];auto& d=s.vertices[i];d.x=v.position.x();d.y=v.position.y();d.z=v.position.z();d.u=v.uv[0];d.v=v.uv[1];}
 auto mask=lightOverlapMask(*m,s,.001f);
 check(mask.size()==2&&!mask[0]&&mask[1],"Light must retain the last opaque surface");
 check(m->indices.size()==6&&m->vertices.size()==6,"Authored geometry was modified");
 // Subpixel skinning differences used to leave the omitted copy in the base
 // depth buffer, creating dark triangles under an additive light. One owner
 // must be selected even if its normals differ, without changing the mesh.
 s.vertices[3].z=.0002f;s.vertices[3].nx=1;
 mask=lightOverlapMask(*m,s,.001f);
 check(!mask[0]&&mask[1],"Near-coincident surfaces have inconsistent ownership");
 s.vertices[3].z=.1f;mask=lightOverlapMask(*m,s,.001f);
 check(mask[0]&&mask[1],"Separated animation surface disappeared");
 s.vertices[3].z=0;s.vertices[3].u=.1f;mask=lightOverlapMask(*m,s,.001f);
 check(mask[0]&&mask[1],"Independent UV/alpha coverage disappeared");
 s.vertices[3].u=0;std::array<uint8_t,2> view{1,0};mask=lightOverlapMask(*m,s,.001f,view);
 check(mask[0],"Hidden first-person copy suppressed a visible face");
 auto t=batchTopology(*m);
 check(t.chunks[0].triangles==std::vector<unsigned>{0,1},"Batched triangle identities changed");
 // A masked draw keeps the triangles both the owners and its soft-alpha subset keep (Source
 // draws a soft part's firm triangles and its core with both), by implicit or listed ids.
 using Ranges=std::vector<std::pair<int,int>>;Ranges kept;
 std::vector<uint8_t> owner{1,1,0,1,1,1},subset{1,0,1,1,1,0};std::vector<unsigned> listed{5,4,3,2,1,0};
 check(keptRanges(kept,0,18,{},0,owner,subset)==1&&kept==Ranges{{0,3},{9,6}},"Owner and subset masks not combined");
 check(keptRanges(kept,0,18,{},0,{},subset)==0&&kept==Ranges{{0,3},{6,9}},"Subset mask alone not applied");
 check(keptRanges(kept,3,12,listed,0,owner,subset)==1&&kept==Ranges{{3,6}},"Listed triangle ids not masked");
 check(keptRanges(kept,0,9,{},3,owner,subset)==0&&kept==Ranges{{0,6}},"Implicit triangle offset not applied");
 keptByNumber(argv[1]);
 std::swap(m->indices[4],m->indices[5]);buildLightOverlaps(*m);
 check(m->lightOverlaps.empty(),"Intentional reverse-wound surface suppressed");
 std::swap(m->indices[4],m->indices[5]);m->materials.resize(2);
 m->materials[0].count=3;m->materials[1].first=3;m->materials[1].count=3;buildLightOverlaps(*m);
 check(m->lightOverlaps.empty(),"Different material layers must remain complete");
 check(m->lightLayerRanks==std::vector<unsigned>{0,1}&&m->tracedLayerRanks==m->lightLayerRanks,"Coplanar material order missing");
 // A lining under its cloth: apart for a ray tracer when one of them is two-sided (it has no order of drawing), as they were made else,
 // and never by the raster's depth steps.
 std::swap(m->indices[4],m->indices[5]);
 for(int sides=0;sides<4;sides++){
  m->materials[0].twoSided=sides&1;m->materials[1].twoSided=sides&2;buildLightOverlaps(*m);
  check(m->lightLayerRanks==std::vector<unsigned>{0,0}&&m->lightOverlaps.empty(),"A lining takes part in the raster's layers");
  check(m->tracedLayerRanks==(sides?std::vector<unsigned>{0,1}:std::vector<unsigned>{0,0}),sides?"A two-sided cloth lies on its lining for a ray tracer":"One-sided layers are moved");
 }
 if(argc>2){auto real=parse(readFile(argv[2]));std::cout<<"Real model: "<<real->vertices.size()<<" vertices, "<<real->indices.size()/3<<" triangles, "<<real->lightOverlaps.size()<<" overlap candidate groups, layers that stand off:";for(size_t i=0;i<real->tracedLayerRanks.size();i++)if(real->tracedLayerRanks[i])std::cout<<' '<<real->materials[i].name<<'='<<real->tracedLayerRanks[i]<<(real->lightLayerRanks[i]==real->tracedLayerRanks[i]?"":" (its lining's side)");std::cout<<'\n';}
 std::cout<<"Coincident flashlight surfaces, animation/UV separation, winding, visibility, masked ranges and lists that replace others passed\n";return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
