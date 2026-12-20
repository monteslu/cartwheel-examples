/* Continuous outcrops behind the ride. Sample in world metres once at
 * track load. The old bank still defines the track edge and crash floor.
 * Detail falls away toward the distant Terrain3D grid. */
static void relief(t3_object *root,const track_desc *t) {
  bool ice=!strcmp(t->theme,"alpine"), sand=!strcmp(t->theme,"desert");
  if(!ice&&!sand&&strcmp(t->theme,"canyon"))return;
  const uint32_t seed=ice?811:sand?1409:719;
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
    } else {
      /* Broad sediment shelves break off along weathered joints. */
      height=2*rock+1.3f*cw_smoothstep(.32f,.56f,rock)+2.3f*cw_smoothstep(.53f,.78f,rock)
             +1.17f*tooth+.6f*fine;
    }
    float rise=cw_smoothstep(1.6f,8,d)*(.14f+.86f*cw_smoothstep(15,34,d));
    h[i*N+j]=bank_surface_y(x,z,bank_kind)-.32f+height*rise*(1-cw_smoothstep(42,58,d));
  }
  const float tint[3]={ice?1:.98f,ice?1:sand?.79f:.52f,ice?1:sand?.51f:.32f};
  t3_material *m=mat(ice?TEX_SNOW:sand?TEX_SAND:TEX_ROCK,tint,1,1,ice?.46f:.68f,.92f);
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
      if(ice) {
        rgb[0]*=.14f+.95f*top;
        rgb[1]*=.24f+.87f*top;
        rgb[2]*=.37f+.78f*top;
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
