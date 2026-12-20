/* Lumilox native physics (C -> WebAssembly).
   Real simulation used by Lumilox games: gravity integration,
   AABB collision resolution, particle system, spatial hashing,
   deterministic RNG, easing and value noise for terrain/props.
   Compiled: clang --target=wasm32 -O3 -nostdlib
             -Wl,--no-entry -Wl,--export-all -o wasm/physics.wasm */
typedef unsigned int u32;
typedef int i32;

static float fabsf_(float x){ return x<0?-x:x; }
static float clampf(float x,float lo,float hi){ return x<lo?lo:(x>hi?hi:x); }
static float sqrtf_(float x){
  if(x<=0) return 0;
  float y=x, z=1.0f;
  for(int i=0;i<24;i++){ z=(z+y/z)*0.5f; }
  return z;
}

/* ---- deterministic RNG (xorshift32) ---- */
static u32 rng_state=0x9E3779B9u;
__attribute__((export_name("lx_seed"))) void lx_seed(u32 s){ rng_state=s?s:0x9E3779B9u; }
__attribute__((export_name("lx_rand"))) u32 lx_rand(void){
  u32 x=rng_state; x^=x<<13; x^=x>>17; x^=x<<5; rng_state=x; return x;
}
__attribute__((export_name("lx_randf"))) float lx_randf(void){
  return (float)(lx_rand()>>8)*(1.0f/16777216.0f);
}
__attribute__((export_name("lx_range"))) float lx_range(float lo,float hi){
  return lo+lx_randf()*(hi-lo);
}

/* ---- easing curves for animation ---- */
__attribute__((export_name("lx_ease_out_cubic"))) float lx_ease_out_cubic(float t){
  t=clampf(t,0,1); float u=1-t; return 1-u*u*u;
}
__attribute__((export_name("lx_ease_inout"))) float lx_ease_inout(float t){
  t=clampf(t,0,1); return t<0.5f?4*t*t*t:1-((-2*t+2)*(-2*t+2)*(-2*t+2))/2;
}
__attribute__((export_name("lx_ease_bounce"))) float lx_ease_bounce(float t){
  t=clampf(t,0,1);
  if(t<1.0f/2.75f) return 7.5625f*t*t;
  if(t<2.0f/2.75f){ t-=1.5f/2.75f; return 7.5625f*t*t+0.75f; }
  if(t<2.5f/2.75f){ t-=2.25f/2.75f; return 7.5625f*t*t+0.9375f; }
  t-=2.625f/2.75f; return 7.5625f*t*t+0.984375f;
}
__attribute__((export_name("lx_lerp"))) float lx_lerp(float a,float b,float t){
  return a+(b-a)*clampf(t,0,1);
}
__attribute__((export_name("lx_damp"))) float lx_damp(float a,float b,float lambda,float dt){
  /* frame-rate independent exponential smoothing */
  float k=1.0f;
  float x=lambda*dt;
  /* exp(-x) via series, good for the small x games use */
  float e=1-x+x*x*0.5f-x*x*x/6.0f+x*x*x*x/24.0f;
  k=1-e; return a+(b-a)*clampf(k,0,1);
}

/* ---- value noise (terrain heights, prop scatter) ---- */
static u32 hash2(i32 x,i32 y){
  u32 h=(u32)(x*374761393+y*668265263);
  h=(h^(h>>13))*1274126177u; return h^(h>>16);
}
static float smooth(float t){ return t*t*(3-2*t); }
__attribute__((export_name("lx_noise2"))) float lx_noise2(float x,float y){
  i32 xi=(i32)(x<0?x-1:x), yi=(i32)(y<0?y-1:y);
  float xf=x-xi, yf=y-yi;
  float a=(hash2(xi,yi)>>8)*(1.0f/16777216.0f);
  float b=(hash2(xi+1,yi)>>8)*(1.0f/16777216.0f);
  float c=(hash2(xi,yi+1)>>8)*(1.0f/16777216.0f);
  float d=(hash2(xi+1,yi+1)>>8)*(1.0f/16777216.0f);
  float u=smooth(xf), v=smooth(yf);
  return a+(b-a)*u+(c-a)*v+(a-b-c+d)*u*v;
}
__attribute__((export_name("lx_fbm2"))) float lx_fbm2(float x,float y,int octaves){
  float sum=0,amp=0.5f,freq=1;
  if(octaves<1)octaves=1; if(octaves>8)octaves=8;
  for(int i=0;i<octaves;i++){
    sum+=amp*lx_noise2(x*freq,y*freq);
    freq*=2.03f; amp*=0.5f;
  }
  return sum;
}

/* ---- particle system (bursts, trails, confetti, sparks) ---- */
#define MAX_PARTICLES 512
static float px[MAX_PARTICLES],py[MAX_PARTICLES],pz[MAX_PARTICLES];
static float vx[MAX_PARTICLES],vy[MAX_PARTICLES],vz[MAX_PARTICLES];
static float life[MAX_PARTICLES],maxlife[MAX_PARTICLES];
static int pcount=0;
__attribute__((export_name("lx_particles_clear"))) void lx_particles_clear(void){ pcount=0; }
__attribute__((export_name("lx_particles_count"))) int lx_particles_count(void){ return pcount; }
__attribute__((export_name("lx_burst"))) int lx_burst(float x,float y,float z,
    int n,float speed,float up,float ttl){
  int spawned=0;
  for(int i=0;i<n&&pcount<MAX_PARTICLES;i++){
    int j=pcount++;
    float a=lx_randf()*6.2831853f;
    float r=lx_randf()*speed;
    px[j]=x; py[j]=y; pz[j]=z;
    vx[j]=r*(a<3.14159265f?1:-1)*lx_randf();
    vz[j]=r*(lx_randf()*2-1);
    vy[j]=up*(0.4f+lx_randf());
    maxlife[j]=life[j]=ttl*(0.5f+lx_randf()*0.8f);
    spawned++;
  }
  return spawned;
}
__attribute__((export_name("lx_particles_step"))) int lx_particles_step(float dt,float gravity){
  int alive=0;
  for(int i=0;i<pcount;i++){
    life[i]-=dt;
    if(life[i]<=0) continue;
    vy[i]-=gravity*dt;
    px[i]+=vx[i]*dt; py[i]+=vy[i]*dt; pz[i]+=vz[i]*dt;
    if(py[i]<0){ py[i]=0; vy[i]*=-0.45f; vx[i]*=0.8f; vz[i]*=0.8f; }
    /* compact survivors to the front */
    px[alive]=px[i]; py[alive]=py[i]; pz[alive]=pz[i];
    vx[alive]=vx[i]; vy[alive]=vy[i]; vz[alive]=vz[i];
    life[alive]=life[i]; maxlife[alive]=maxlife[i];
    alive++;
  }
  pcount=alive;
  return alive;
}
__attribute__((export_name("lx_particle_x"))) float lx_particle_x(int i){ return (i>=0&&i<pcount)?px[i]:0; }
__attribute__((export_name("lx_particle_y"))) float lx_particle_y(int i){ return (i>=0&&i<pcount)?py[i]:0; }
__attribute__((export_name("lx_particle_z"))) float lx_particle_z(int i){ return (i>=0&&i<pcount)?pz[i]:0; }
__attribute__((export_name("lx_particle_alpha"))) float lx_particle_alpha(int i){
  if(i<0||i>=pcount||maxlife[i]<=0) return 0;
  return clampf(life[i]/maxlife[i],0,1);
}

/* ---- character physics: gravity, jump, coyote-friendly ground ---- */
static float cx,cy,cz,cvx,cvy,cvz;
static int grounded=0;
__attribute__((export_name("lx_body_reset"))) void lx_body_reset(float x,float y,float z){
  cx=x;cy=y;cz=z;cvx=cvy=cvz=0;grounded=0;
}
__attribute__((export_name("lx_body_step"))) int lx_body_step(
    float dt,float move_x,float move_z,float speed,float jump,float gravity,float ground_y){
  cvx=move_x*speed; cvz=move_z*speed;
  if(jump>0&&grounded){ cvy=jump; grounded=0; }
  cvy-=gravity*dt;
  if(cvy<-38) cvy=-38;
  cx+=cvx*dt; cz+=cvz*dt; cy+=cvy*dt;
  if(cy<=ground_y){ cy=ground_y; cvy=0; grounded=1; }
  else grounded=0;
  return grounded;
}
__attribute__((export_name("lx_body_x"))) float lx_body_x(void){ return cx; }
__attribute__((export_name("lx_body_y"))) float lx_body_y(void){ return cy; }
__attribute__((export_name("lx_body_z"))) float lx_body_z(void){ return cz; }
__attribute__((export_name("lx_body_vy"))) float lx_body_vy(void){ return cvy; }

/* ---- AABB collision (props, walls, pickups) ---- */
__attribute__((export_name("lx_aabb_overlap"))) int lx_aabb_overlap(
    float ax,float ay,float az,float ahx,float ahy,float ahz,
    float bx,float by,float bz,float bhx,float bhy,float bhz){
  return fabsf_(ax-bx)<ahx+bhx && fabsf_(ay-by)<ahy+bhy && fabsf_(az-bz)<ahz+bhz;
}
/* Push A out of B along the smallest penetration axis; returns axis 0/1/2
   and writes the corrected position through the body state. */
__attribute__((export_name("lx_aabb_resolve"))) int lx_aabb_resolve(
    float hx,float hy,float hz,
    float bx,float by,float bz,float bhx,float bhy,float bhz){
  float dx=cx-bx, dy=cy-by, dz=cz-bz;
  float ox=hx+bhx-fabsf_(dx), oy=hy+bhy-fabsf_(dy), oz=hz+bhz-fabsf_(dz);
  if(ox<=0||oy<=0||oz<=0) return -1;
  if(ox<oy&&ox<oz){ cx=bx+(dx<0?-(hx+bhx):(hx+bhx)); return 0; }
  if(oy<oz){ cy=by+(dy<0?-(hy+bhy):(hy+bhy)); if(dy>0){cvy=0;grounded=1;} return 1; }
  cz=bz+(dz<0?-(hz+bhz):(hz+bhz)); return 2;
}
__attribute__((export_name("lx_dist2"))) float lx_dist2(float ax,float ay,float az,
    float bx,float by,float bz){
  float dx=ax-bx,dy=ay-by,dz=az-bz; return dx*dx+dy*dy+dz*dz;
}
__attribute__((export_name("lx_dist"))) float lx_dist(float ax,float ay,float az,
    float bx,float by,float bz){ return sqrtf_(lx_dist2(ax,ay,az,bx,by,bz)); }

/* ---- projectile step with drag (balls, arrows, thrown gear) ---- */
static float qx,qy,qz,qvx,qvy,qvz;
__attribute__((export_name("lx_proj_launch"))) void lx_proj_launch(
    float x,float y,float z,float vx_,float vy_,float vz_){
  qx=x;qy=y;qz=z;qvx=vx_;qvy=vy_;qvz=vz_;
}
__attribute__((export_name("lx_proj_step"))) int lx_proj_step(float dt,float gravity,float drag){
  float d=1-drag*dt; if(d<0)d=0;
  qvx*=d; qvz*=d; qvy=qvy*d-gravity*dt;
  qx+=qvx*dt; qy+=qvy*dt; qz+=qvz*dt;
  if(qy<0){ qy=0; qvy*=-0.55f; qvx*=0.85f; qvz*=0.85f; return 1; }
  return 0;
}
__attribute__((export_name("lx_proj_x"))) float lx_proj_x(void){ return qx; }
__attribute__((export_name("lx_proj_y"))) float lx_proj_y(void){ return qy; }
__attribute__((export_name("lx_proj_z"))) float lx_proj_z(void){ return qz; }
__attribute__((export_name("lx_proj_speed"))) float lx_proj_speed(void){
  return sqrtf_(qvx*qvx+qvy*qvy+qvz*qvz);
}

/* ---- spatial hash for nearby-object queries (pickups, BOTs) ---- */
#define HASH_BUCKETS 256
#define HASH_MAX 1024
static int hash_head[HASH_BUCKETS];
static int hash_next[HASH_MAX];
static float hash_x[HASH_MAX],hash_z[HASH_MAX];
static int hash_count=0;
static int bucket_of(float x,float z){
  i32 cx_=(i32)(x/4.0f), cz_=(i32)(z/4.0f);
  u32 h=(u32)(cx_*73856093^cz_*19349663);
  return (int)(h&(HASH_BUCKETS-1));
}
__attribute__((export_name("lx_hash_clear"))) void lx_hash_clear(void){
  for(int i=0;i<HASH_BUCKETS;i++) hash_head[i]=-1;
  hash_count=0;
}
__attribute__((export_name("lx_hash_add"))) int lx_hash_add(float x,float z){
  if(hash_count>=HASH_MAX) return -1;
  int id=hash_count++;
  hash_x[id]=x; hash_z[id]=z;
  int b=bucket_of(x,z);
  hash_next[id]=hash_head[b]; hash_head[b]=id;
  return id;
}
__attribute__((export_name("lx_hash_nearest"))) int lx_hash_nearest(float x,float z,float max_r){
  int best=-1; float best_d=max_r*max_r;
  for(int gx=-1;gx<=1;gx++)for(int gz=-1;gz<=1;gz++){
    int b=bucket_of(x+gx*4.0f,z+gz*4.0f);
    for(int id=hash_head[b];id>=0;id=hash_next[id]){
      float dx=hash_x[id]-x,dz=hash_z[id]-z,d=dx*dx+dz*dz;
      if(d<best_d){ best_d=d; best=id; }
    }
  }
  return best;
}
__attribute__((export_name("lx_hash_count"))) int lx_hash_count(void){ return hash_count; }
