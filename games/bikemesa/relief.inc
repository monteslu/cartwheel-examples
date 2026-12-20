/* Continuous outcrops behind the ride. Sample in world metres once at
 * track load. The old bank still defines the track edge and crash floor.
 * Detail falls away toward the distant Terrain3D grid. */
static void relief(t3_object *root,const track_desc *t) {
  bool ice=!strcmp(t->theme,"alpine"), sand=!strcmp(t->theme,"desert");
  const theme *th=theme_for(t->theme);
  /* Built streets need flat foundations. The road and ground-light passes
   * cover these maps, including the grandstand and suburban lawns. */
  if(bank_kind>=2)return;
  bool canyon=!strcmp(t->theme,"canyon"), moon=!strcmp(t->theme,"moon");
  bool mars=!strcmp(t->theme,"mars"), crystal=!strcmp(t->theme,"cosmic");
  bool snow=!strcmp(t->theme,"xmas"), sugar=!strcmp(t->theme,"candy");
  bool forest=!strcmp(t->theme,"jungle"), fall=!strcmp(t->theme,"autumn");
  bool ocean=!strcmp(t->theme,"coast"), beach=!strcmp(t->theme,"beach");
  bool midway=!strcmp(t->theme,"circus"), toy=!strcmp(t->theme,"toybox");
  const uint32_t seed=ice?811:sand?1409:canyon?719:terrain_seed;
  /* Offset impact centres, sizes and lip heights independently. Evaluate
   * adjacent cells too so the signed rim distance stays continuous. */
  int impacts=(int)(t->length+104)/23+4;
  float bowls[impacts][3];
  if(moon||mars)for(int i=0;i<impacts;i++){
    bowls[i][0]=23*i-75+17*n3h(i,0,1,seed);
    bowls[i][1]=14+23*n3h(i,0,2,seed);
    bowls[i][2]=4+8*n3h(i,0,3,seed);
  }
  enum { N=49 };
  const int nx=(int)(t->length+104)*2+1;
  float *h=malloc(sizeof(float)*nx*N);
  if(!h)return;
  float depth[N];
  for(int j=0;j<N;j++)depth[j]=1.6f+j*(.44f+.015f*j);
  for(int i=0;i<nx;i++)for(int j=0;j<N;j++) {
    float x=.5f*i-52,d=depth[j],z=-TRACK_HALF_W-.3f-d;
    float warp=noise3(x*.068f,0,z*.083f,seed)-.5f;
    float u=x+warp*4,v=z+warp*3;
    float mass=noise3(.051f*u,0,.069f*v,seed+1);
    float seam=noise3(.17f*u,0,.14f*v,seed+2);
    float tooth=noise3(.44f*u,0,.51f*v,seed+3);
    float fine=noise3(.91f*x,0,.81f*z,seed+4);
    float rock=mass+.41f*(seam-.5f)+.22f*(tooth-.5f);
    float height;
    if(ice) {
      height=11*rock+4.2f*fabsf(seam-.5f)+1.5f*tooth+.44f*fine;
    } else if(sand) {
      height=4*mass+1.5f*seam+.43f*tooth+.17f*fine;
    } else if(moon||mars){
      float rim=100;
      int cell=(int)((x+75)/23);
      for(int k=cell-1;k<=cell+1;k++){
        float a=u-bowls[k][0],b=d-bowls[k][1];
        rim=fminf(rim,sqrtf(a*a+b*b)-bowls[k][2]);
      }
      float ejecta=1-cw_smoothstep(0,3.8f,fabsf(rim+.58f*tooth));
      height=(mars?7:3)*rock+1.2f*seam+.55f*fine+3.7f*ejecta;
      height*=.12f+.88f*cw_smoothstep(-4,0,rim);
    } else if(crystal){
      height=1.2f*mass+8*cw_smoothstep(.42f,.71f,rock)+2*seam;
    } else if(ocean){
      float ledge=cw_smoothstep(.35f,.66f,rock);
      height=(t->corkscrew_count?5:10)*ledge+2.6f*seam+.85f*fine;
    } else if(forest||fall){
      height=(forest?7:4)*mass+2.8f*seam+tooth+.56f*fine;
    } else if(snow||sugar||beach){
      float drift=noise3(.029f*u,0,.123f*v,seed+7);
      height=(beach?2.6f:snow?4:3)*drift+1.7f*mass+.45f*seam+.19f*tooth;
    } else if(midway||toy){
      height=(toy?3:5)*cw_smoothstep(.21f,.85f,mass)+1.4f*seam+.28f*tooth;
    } else if(!canyon){
      height=6*rock+3*fabsf(seam-.5f)+tooth+.64f*fine;
    } else {
      /* Broad sediment shelves break off along weathered joints. */
      height=2*rock+1.3f*cw_smoothstep(.32f,.56f,rock)+2.3f*cw_smoothstep(.53f,.78f,rock)
             +1.17f*tooth+.6f*fine;
    }
    float rise=cw_smoothstep(1.6f,8,d)*(.14f+.86f*cw_smoothstep(15,34,d));
    h[i*N+j]=bank_surface_y(x,z,bank_kind)-.32f+height*rise*(1-cw_smoothstep(42,58,d));
  }
  const float tint[3]={ice?1:.98f,ice?1:sand?.79f:.52f,ice?1:sand?.51f:.32f};
  int tex=ice||snow||sugar?TEX_SNOW:sand||beach?TEX_SAND:forest||fall?TEX_MOSSROCK:
          midway||toy?TEX_GRASS:TEX_ROCK;
  const float *base=ice||sand||canyon?tint:forest||fall||toy?th->tuft:th->far;
  t3_material *m=mat(tex,base,1,1,ice||snow||sugar?.46f:.68f,.92f);
  m->vertex_colors=true;
  far_mat(m);
  /* Chunks share border samples. Estimate sky exposure in four directions
   * from the complete height field so the shading joins across boundaries. */
  for(int start=0;start<nx-1;start+=80) {
    mb b={.colors=true};
    for(int i=start;i<=start+80&&i<nx;i++)for(int j=0;j<N;j++) {
      int a=i?i-1:i,c=i+1<nx?i+1:i,l=j?j-1:j,r=j+1<N?j+1:j;
      float x=.5f*i-52,z=-TRACK_HALF_W-.3f-depth[j],y=h[i*N+j];
      float dx=(h[c*N+j]-h[a*N+j])/(.5f*(c-a));
      float dz=(h[i*N+l]-h[i*N+r])/(depth[r]-depth[l]);
      float up=1/sqrtf(1+dx*dx+dz*dz),block=0;
      for(int dir=-1;dir<=1;dir+=2) {
        float hx=0,hz=0;
        for(int k=1;k<=16;k*=2) {
          int p=i+k*dir,q=j+k*dir;
          if(p>=0&&p<nx)hx=fmaxf(hx,(h[p*N+j]-y)/(.5f*k));
          if(q>=0&&q<N)hz=fmaxf(hz,(h[i*N+q]-y)/fabsf(depth[q]-depth[j]));
        }
        block+=hx/sqrtf(1+hx*hx)+hz/sqrtf(1+hz*hz);
      }
      float grain=noise3(.52f*x,.4f*y,.45f*z,seed+5);
      float bed=noise3(.07f*x,.87f*y+.34f*grain,.092f*z,seed+6);
      float shade=(1-.22f*block)*(.28f+.93f*grain+.64f*bed);
      float top=cw_smoothstep(.44f,.96f,up+.21f*(grain-.5f));
      /* Project steep faces vertically so a metre of cliff still has a
       * metre of stone texture even when it spans a short horizontal run. */
      float face=1-cw_smoothstep(.28f,.78f,up);
      int id=mb_v(&b,(t3_vec3){x,y,z},(t3_vec3){-dx,1,-dz},
                  .23f*x+.077f*z+.19f*grain,.20f*z-.11f*x+.27f*y+.15f*bed+.16f*face,shade);
      float *rgb=b.col+3*id;
      if(ice||snow) {
        rgb[0]*=.14f+.95f*top;
        rgb[1]*=.24f+.87f*top;
        rgb[2]*=.37f+.78f*top;
      } else if(forest||fall||ocean||midway||toy){
        rgb[0]*=.45f+top*(fall?1.8f:.65f);
        rgb[1]*=.57f+top*1.05f;
        rgb[2]*=.81f+.24f*top;
      } else if(crystal||sugar){
        rgb[0]*=.47f+1.21f*bed;
        rgb[1]*=.55f+top*.66f;
        rgb[2]*=1.62f-.62f*bed;
      } else {
        rgb[0]*=.47f+.65f*top;
        rgb[1]*=.48f+.74f*top;
        rgb[2]*=.58f+.63f*top;
      }
      if(i>start&&j) {
        mb_t(&b,id-N-1,id,id-N);
        mb_t(&b,id-N-1,id-1,id);
      }
    }
    t3_geometry *g=mb_done(&b);
    add(root,g,m,false);
    t3_release(g);
  }
  t3_release(m);
  free(h);
}
