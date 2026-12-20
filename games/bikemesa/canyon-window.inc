/* A rounded sandstone fin cut by a tunnel. The box and cylinder are
 * signed distance functions. The displaced result only preserves sign.
 * Polygonize once at track load, independent of the riding surface. */
static float fin_field(float x,float y,float z) {
  float seam=noise3(x*.21f,y*.67f,z*.34f,840)-.5f;
  float warp=noise3(x*.29f,y*.16f,z*.25f,662)-.5f;
  float flute=noise3(x*.8f+.07f*y,y*.1f,z*.54f,740)-.5f;
  float a=fabsf(x+.23f*y+1.3f*warp)-6.35f+.28f*y;
  float shoulder=1.56f*expf(-.39f*(x+4)*(x+4))-.72f*expf(-.52f*(x-3)*(x-3));
  float b=fabsf(y-1.58f)-3.02f-.02f*x+1.1f*warp-shoulder;
  float c=fabsf(z-.83f*warp-.16f*x)-1.18f+.096f*y+.85f*flute;
  float u=fmaxf(a,0),v=fmaxf(b,0),w=fmaxf(c,0);
  float box=sqrtf(u*u+v*v+w*w)+fminf(0,fmaxf(a,fmaxf(b,c)))-1;
  float dx=x+.34f*z+.38f*warp+.4f,dy=y+.24f-.11f*x;
  float tunnel=3.96f-sqrtf(dx*dx+1.18f*dy*dy);
  float bedding=noise3(.19f*x,2.18f*y+.18f*x,.21f*z,901)-.5f;
  float erosion=.75f*seam+.67f*flute+.48f*bedding+.39f*(noise3(x*1.25f,y*1.48f,z*.9f,66)-.5f);
  return fmaxf(fmaxf(box,tunnel)+erosion,fmaxf(fabsf(x)-9.82f,fmaxf(fabsf(z)-3.86f,fabsf(y-1.5f)-6.32f)));
}

static void canyon_window(t3_object *root,t3_material *stone) {
  /* One surface-net vertex per straddling cell. Join the four cells
   * around each sign-changing edge, winding toward the solid's exterior. */
  enum { X=81,Y=53,Z=33,N=X*Y*Z };
  const int stride[]={1,X,X*Y};
  const float step=.25f, cx=40, cz=-17;
  float cy=bank_surface_y(cx,cz,0);
  float *field=malloc(N*sizeof *field);
  int *ids=malloc(N*sizeof *ids);
  if(!field||!ids) {free(field);free(ids);return;}
  mb mesh={0};
  for(int k=0;k<Z;k++)for(int j=0;j<Y;j++)for(int i=0;i<X;i++)
    field[i+X*(j+Y*k)]=fin_field(i*step-10,j*step-5,k*step-4);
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
    ids[q]=mb_v(&mesh,(t3_vec3){cx+x,cy+y,cz+z},(t3_vec3){g[0],g[1],g[2]},
                .18f*(x+.6f*z),.21f*(y+.035f*x+.59f*noise3(x*.3f,y*.17f,z*.21f,410)),1);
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
  t3_material *rust=t3_material_clone(stone);
  rust->color=lin(.68f,.34f,.22f);
  add(root,geo,rust,true);
  t3_release(rust);
  t3_release(geo);
}
