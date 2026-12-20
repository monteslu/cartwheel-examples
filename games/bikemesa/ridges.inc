/* Landmarks along the back bank. Local coordinates run from -10 to 10
 * across, -5 to 8 vertically, and -4 to 4 in depth. Each formation is
 * sampled once at load. No collision, simulation or random stream state. */
enum ridge_kind { RIDGE_RED, RIDGE_ICE, RIDGE_DUNE };
typedef struct {
  float x,y,z, width,height,depth, lean,taper,round;
} ridge_block; /* half extents, horizontal drift and narrowing per metre */
typedef struct { float x,y,rx,ry,slant; } ridge_cut;
typedef struct {
  float x,z,sx,sy;
  ridge_block blocks[5];
  ridge_cut cuts[3];
} ridge_site;

static const ridge_site ridges[][4]={
  [RIDGE_RED]={
    /* Open span, tilted keystone, deep west buttress. */
    {34,-12,2.10f,1.28f,
      {{0,.7f,0,8.4f,5.4f,1.85f,-.12f,.24f,1.3f},
       {-5,2,.6f,2.1f,5.2f,2,.14f,.16f,1},
       {6,0,1.6f,2.4f,3.9f,1.5f,-.24f,.17f,.9f}},
      {{.3f,.1f,5.1f,4.55f,.14f}}},
    /* A cap balanced on a narrow stem and a pair of split needles. */
    {152,-15,1.9f,1.14f,
      {{-2,.4f,0,2.1f,5.2f,1.7f,.24f,.25f,1},
       {-.7f,5.1f,0,4,1.65f,2.1f,.1f,.32f,1.3f},
       {5,0,-1,1.3f,5,1.4f,.05f,.17f,.65f},
       {7,-1,.5f,1.15f,3.95f,1,.2f,.1f,.55f}},{{0}}},
    /* The break between the two walls frames the ascent out of the ravine. */
    {239,-16,2.54f,1.52f,
      {{-6,1.3f,0,2.85f,6.1f,2.1f,-.14f,.14f,.76f},
       {-3,.3f,1,1.55f,4.8f,1.8f,-.12f,.18f,.52f},
       {5,.1f,-.5f,3.87f,5,2,.43f,.14f,.95f},
       {3,-2,1,2,3,1.1f,.28f,.3f,.64f}},{{-6.32f,3.3f,.81f,1.34f,-.2f}}},
    {313,-14,2.39f,1.23f,
      {{0,.5f,0,8.6f,5.5f,1.6f,.11f,.18f,1.5f},
       {3,1.6f,1,2.7f,5.7f,1.6f,-.26f,.24f,1}},
      {{-3,.5f,3.9f,3.7f,.19f},{4.5f,-.65f,2.1f,4.8f,-.25f}}}
  },
  [RIDGE_ICE]={
    /* Leaning seracs, a blue ice cave, then a shattered icefall. */
    {31,-10,1.81f,1.33f,
      {{-6,-.6f,-1,1.65f,4.2f,1,.4f,.09f,.44f},
       {-2,1,1,1.9f,6,1.62f,.44f,.16f,.27f},
       {1.7f,-.5f,0,1.13f,5.2f,1.35f,.36f,.13f,.23f},
       {5,-1,1,2.2f,4.6f,1.3f,.64f,.16f,.35f}},{{0}}},
    {115,-13,2.12f,1.31f,
      {{0,0,0,8.6f,4.9f,2.5f,-.21f,.23f,1.1f},
       {4,2,-.4f,2.6f,5.5f,2.2f,-.31f,.19f,.5f}},
      {{-1,-1,4.7f,4.7f,.3f},{5,4,.5f,5,-.45f}}},
    {218,-13,2.05f,1.35f,
      {{-3,.5f,-.3f,3.6f,5.1f,2,-.23f,.27f,.33f},
       {1,1,.7f,1.7f,6.3f,1.7f,.13f,.17f,.2f},
       {5,-2,1.2f,2.7f,3.7f,1.4f,.34f,.2f,.26f}},
      {{-2,4,.53f,4,.22f},{1,5.5f,.35f,2,.32f}}},
    {285,-14,2.4f,1.25f,
      {{-4,0,1,3,5,1.8f,-.3f,.09f,.34f},
       {2,1,0,2,6.5f,1.2f,-.68f,.22f,.42f},
       {6,0,-1,1.33f,5.1f,2,-.43f,.04f,.35f},
       {0,-1,1,5,3,1.7f,.45f,.23f,.5f}},{{-4,5,.4f,5,-.22f}}}
  },
  [RIDGE_DUNE]={
    /* Wind-pitted limestone, mushroom rocks, then a high oval eye. */
    {55,-12,2.24f,1.22f,
      {{-2,1,0,5.4f,5.6f,2.4f,.3f,.18f,2.2f},
       {4,-.3f,.8f,4.2f,4.35f,2,.13f,.4f,1.85f}},
      {{-2.4f,2.6f,2.85f,2.4f,.34f},{3.1f,.6f,2.35f,1.88f,.3f},{2,4.35f,1,.8f,.25f}}},
    {147,-13,1.82f,1.21f,
      {{-4,0,0,1.55f,4.6f,1.3f,-.12f,.14f,1},
       {-4,3.1f,0,3.3f,1.2f,2,.4f,.39f,1.1f},
       {3,.25f,0,2.5f,6,2.2f,.16f,.25f,1.7f},
       {3.8f,5.6f,0,4,1.4f,2.8f,.27f,.12f,1.36f}},{{0}}},
    {227,-14,2.26f,1.38f,
      {{-5,.6f,0,2.6f,5.2f,1.9f,.51f,.24f,1.54f},
       {1,-1,.2f,5,3.6f,1.75f,.43f,.18f,1.66f},
       {4,0,-1,1.5f,4.7f,1.4f,.63f,.14f,.86f}},
      {{-5,1.8f,1.4f,2.3f,.65f}}},
    {331,-14,2.2f,1.15f,
      {{-.6f,1,0,5,6.4f,2.4f,-.46f,.22f,2},
       {5,-.7f,-.5f,2.1f,4.7f,1.5f,-.56f,.14f,1}},
      {{-.76f,2.55f,3.25f,3.45f,-.53f}}}
  }
};

static float ridge_field(const ridge_site *s,enum ridge_kind kind,float x,float y,float z) {
  uint32_t seed=(uint32_t)s->x;
  float warp=noise3(x*.3f,y*.16f,z*.25f,seed)-.5f;
  float flute=noise3(x*.76f+.07f*y,y*.14f,z*.54f,seed+1)-.5f;
  float bed=noise3(.22f*x,1.73f*y+.16f*x,.32f*z,seed+2)-.5f;
  float d=100;
  for(int i=0;i<5&&s->blocks[i].width;i++) {
    const ridge_block *b=&s->blocks[i];
    float dy=y-b->y;
    float a=fabsf(x-b->x-dy*b->lean+.9f*warp)+dy*b->taper-b->width+b->round;
    float h=fabsf(dy+.13f*x+.55f*warp)-b->height+b->round;
    float c=fabsf(z-b->z-.11f*x+.85f*flute)-b->depth+b->round+.08f*dy;
    float u=fmaxf(a,0),v=fmaxf(h,0),w=fmaxf(c,0);
    float box=sqrtf(u*u+v*v+w*w)+fminf(0,fmaxf(a,fmaxf(h,c)))-b->round;
    d=fminf(d,box);
  }
  for(int i=0;i<3&&s->cuts[i].rx;i++) {
    const ridge_cut *c=&s->cuts[i];
    float dy=y-c->y;
    float u=(x-c->x+.29f*z-c->slant*dy+.55f*warp)/c->rx,v=dy/c->ry;
    d=fmaxf(d,(1-sqrtf(u*u+v*v))*fminf(c->rx,c->ry));
  }
  float grain=noise3(1.54f*x,.81f*y,1.33f*z,seed+3)-.5f;
  float erosion=kind==RIDGE_ICE?1.14f*flute+.29f*grain:.85f*bed+.63f*flute+.31f*grain;
  /* Keep the zero set off the outside grid planes. */
  return fmaxf(d+erosion,fmaxf(fabsf(x)-9.82f,fmaxf(fabsf(z)-3.86f,fabsf(y-1.5f)-6.32f)));
}

static void ridge_build(t3_object *root,const ridge_site *s,enum ridge_kind kind,t3_material *stone) {
  /* One surface-net vertex per straddling cell. Join the four cells
   * around each sign-changing edge, winding toward the solid's exterior. */
  enum { X=81,Y=53,Z=33,N=X*Y*Z };
  const int stride[]={1,X,X*Y};
  const float step=.25f, cx=s->x, cz=s->z;
  float cy=ground_at(cx);
  float *field=malloc(N*sizeof *field);
  int *ids=malloc(N*sizeof *ids);
  if(!field||!ids) {free(field);free(ids);return;}
  mb mesh={.colors=true};
  for(int k=0;k<Z;k++)for(int j=0;j<Y;j++)for(int i=0;i<X;i++)
    field[i+X*(j+Y*k)]=ridge_field(s,kind,i*step-10,j*step-5,k*step-4);
  for(int k=0;k<Z-1;k++)for(int j=0;j<Y-1;j++)for(int i=0;i<X-1;i++) {
    int q=i+X*(j+Y*k),crossings=0;
    float p[3]={0},g[3]={0};
    for(int h=0;h<8;h++) {
      int r=q+(h&1)+((h>>1)&1)*X+(h>>2)*X*Y;
      for(int d=0;d<3;d++)if(!(h&(1<<d))) {
        float a=field[r],b=field[r+stride[d]];
        g[d]+=b-a;
        if((a<0)==(b<0))continue;
        for(int t=0;t<3;t++)p[t]+=(h>>t)&1;
        p[d]+=a/(a-b);
        crossings++;
      }
    }
    if(!crossings)continue;
    float x=(i+p[0]/crossings)*step-10,y=(j+p[1]/crossings)*step-5,z=(k+p[2]/crossings)*step-4;
    if(g[0]*g[0]+g[1]*g[1]+g[2]*g[2]<1e-10f)g[1]=1;
    float wx=cx+x*s->sx,wz=cz+z*1.25f;
    /* Extend the buried skirt into the terrain on steep downslopes. */
    float wy=cy+y*s->sy;
    if(y<0)wy+=cw_smoothstep(0,4,-y)*fminf(0,bank_surface_y(wx,wz,bank_kind)-cy);
    t3_vec3 normal={g[0]/s->sx,g[1]/s->sy,g[2]/1.25f};
    float seam=noise3(.39f*x,.8f*y,.45f*z,(uint32_t)cx);
    float bed=y+.34f*seam+.048f*x;
    int id=ids[q]=mb_v(&mesh,(t3_vec3){wx,wy,wz},normal,
                       .21f*(x+.6f*z),kind==RIDGE_ICE?.25f*bed:.13f*bed,1);
    float up=normal.y/sqrtf(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z);
    float shade=(.58f+.42f*cw_smoothstep(-1,2,y))*(.66f+.34f*cw_smoothstep(-.7f,.3f,up));
    float *rgb=mesh.col+3*id;
    if(kind==RIDGE_ICE) {
      /* Stress lines run obliquely down the blue face. Snow gathers on shelves. */
      float joint=noise3(1.3f*x-.51f*y,.18f*y,.62f*z,(uint32_t)cx+7);
      float vein=1-cw_smoothstep(.01f,.105f,fabsf(joint-.45f));
      float frost=cw_smoothstep(.16f,.56f,up+.18f*seam+.035f*y);
      frost+=(1-frost)*(.38f*vein+.29f*cw_smoothstep(.42f,.81f,joint));
      shade*=.72f+.41f*joint;
      rgb[0]=shade*(.055f+.9f*frost);
      rgb[1]=shade*(.36f+.32f*seam+.44f*frost);
      rgb[2]=shade*(.76f+.32f*frost);
    } else {
      float layer=noise3(.13f*x,bed*1.46f,.12f*z,(uint32_t)cx);
      shade*=.72f+.33f*seam+.21f*layer;
      float sun=cw_smoothstep(.22f,.8f,up);
      rgb[0]=shade*(.72f+.35f*layer+.32f*sun);
      rgb[1]=shade*(.44f+.57f*layer+.55f*sun);
      rgb[2]=shade*(.31f+.65f*layer+.65f*sun);
    }
    if(!i||!j||!k)continue;
    for(int d=0;d<3;d++) {
      if((field[q]<0)==(field[q+stride[d]]<0))continue;
      int a=stride[(d+1)%3],b=stride[(d+2)%3];
      if(field[q]>=0){int tmp=a;a=b;b=tmp;}
      mb_t(&mesh,ids[q],ids[q-a],ids[q-a-b]);
      mb_t(&mesh,ids[q],ids[q-a-b],ids[q-b]);
    }
  }
  free(ids);free(field);
  t3_geometry *geo=mb_done(&mesh);
  add(root,geo,stone,true);
  t3_release(geo);
}

static void ridge_landmarks(t3_object *root,enum ridge_kind kind) {
  static const float colors[][3]={{.79f,.39f,.24f},{1,1,1},{1,.84f,.56f}};
  bool ice=kind==RIDGE_ICE;
  t3_material *stone=mat(ice?TEX_SNOW:TEX_SANDSTONE,colors[kind],1,1,ice?.26f:.56f,ice?.36f:.92f);
  stone->vertex_colors=true;
  for(int i=0;i<(int)CW_ARRAY_LEN(ridges[kind]);i++)ridge_build(root,&ridges[kind][i],kind,stone);
  t3_release(stone);
}
