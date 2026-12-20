/* All choices are local to the crown. The track RNG drives placement only.
 * Closed, uneven cores carry the shadow. Folded sprays at the silhouette
 * leave gaps between the branches without an alpha test or a second pass. */
static t3_geometry *leaf_cluster(bool autumn,int variant,bool distant) {
  uint32_t seed=terrain_seed+73*variant;
  mb b={.colors=true};
  int ring=distant?7:11,rows=distant?4:6;
  for(int j=0;j<=rows;j++)for(int i=0;i<=ring;i++){
    float a=6.2831853f*i/ring,lat=3.14159265f*j/rows;
    float x=cw_sin(lat)*cw_cos(a),y=cw_cos(lat),z=cw_sin(lat)*cw_sin(a);
    float lump=noise3(2*x,2*y,2*z,seed);
    float r=.62f+.48f*lump;
    int v=mb_v(&b,(t3_vec3){x*r,y*r*.78f,z*r},(t3_vec3){x,y+.24f,z},
               (float)i/ring,(float)j/rows,.49f+.27f*y+.26f*lump);
    if(i&&j){
      mb_t(&b,v-ring-2,v-ring-1,v-1);
      mb_t(&b,v-ring-1,v,v-1);
    }
  }
  int count=distant?12:46;
  for(int i=0;i<count;i++){
    float a=2.3999632f*i+.6f*n3h(i,0,0,seed);
    float y=2*n3h(i,1,0,seed)-1,rr=sqrtf(1-y*y),c=cw_cos(a),s=cw_sin(a);
    float r=.69f+.23f*n3h(i,2,0,seed),size=.13f+.17f*n3h(i,3,0,seed);
    float slope=.96f*n3h(i,4,0,seed)-.33f+y*.41f;
    float shade=.8f+.42f*y+.67f*n3h(i,5,0,seed);
    t3_vec3 n={c*rr,.68f+.6f*y,s*rr};
    for(int k=0;k<5;k++){
      float u=k==0?-.9f:k==4?1.1f:.21f;
      float v=k==1?-.84f:k==3?.84f:0;
      float d=r*rr+size*u;
      float h=r*y*.75f+size*(u*slope+(k==2?.41f:-.09f));
      int id=mb_v(&b,(t3_vec3){c*d-s*v*size,h,s*d+c*v*size},n,
                  .31f*i+.22f*u,.13f*i+.21f*v,shade*(.92f+.24f*u));
      float *rgb=b.col+3*id;
      if(autumn)rgb[1]*=.49f+n3h(i,6,0,seed);
      else rgb[0]*=.54f+.86f*n3h(i,6,0,seed);
    }
    int a0=b.nv-5;
    for(int k=0;k<4;k++){
      const int edge[]={0,1,4,3,0};
      mb_t(&b,a0+2,a0+edge[k],a0+edge[k+1]);
      mb_t(&b,a0+2,a0+edge[k+1],a0+edge[k]);
    }
  }
  return mb_done(&b);
}

/* Each bough has an arching spine and a pair of ragged, drooping fans.
 * Light reaches the leading tips and catches only the upper snow. */
static t3_geometry *pine_boughs(int variant,float snow) {
  mb b={.colors=true};
  uint32_t seed=terrain_seed+317*variant;
  for(int i=0;i<87;i++){
    float t=i/87.f,turn=i*2.3999632f+.54f*n3h(i,0,0,seed);
    float c=cw_cos(turn),s=cw_sin(turn);
    float radius=(1-t)*(.75f+.47f*n3h(i,1,0,seed))+.03f;
    float y=.12f+.84f*t,fall=.062f+.15f*n3h(i,2,0,seed);
    float light=.44f+.78f*n3h(i,3,0,seed)+t*.45f;
    for(int j=0;j<=5;j++){
      float f=j*.2f,d=radius*f;
      float w=(.10f+.29f*cw_sin(3.14159265f*f))*radius;
      for(int k=-1;k<=1;k++){
        float wing=k*w*(.65f+.57f*n3h(i,j,k,seed));
        float h=y+f*(.052f*t-fall*radius)+.034f*cw_sin(f*4)-fabsf(wing)*.24f;
        float shade=light*(.35f+.94f*f)*(k?.76f:1);
        int id=mb_v(&b,(t3_vec3){c*d-s*wing,h,s*d+c*wing},
          (t3_vec3){c*.56f-s*k,.9f,s*.56f+c*k},f+.34f*i,k*.46f+.17f*i,shade);
        float frost=snow*cw_smoothstep(.34f,.83f,n3h(i,j,4,seed)+.25f*t-.18f*k*k);
        float *rgb=b.col+id*3;
        rgb[0]+=frost*2.7f;rgb[1]+=frost*2.15f;rgb[2]+=frost*3.5f;
        if(j&&k>-1){
          mb_t(&b,id-4,id-3,id);mb_t(&b,id-4,id,id-1);
          mb_t(&b,id-4,id,id-3);mb_t(&b,id-4,id-1,id);
        }
      }
    }
  }
  return mb_done(&b);
}

/* The centre rib remains continuous. Individual leaflets separate at the tips. */
static t3_geometry *palm_leaf(void) {
  mb b={0};
  for(int i=0;i<19;i++)for(int side=-1;side<=1;side+=2){
    float t=i/19.f,w=(.08f+.49f*cw_sin(t*3.14f))*(.75f+.43f*n3h(i,side,0,terrain_seed));
    for(int j=0;j<3;j++)for(int k=0;k<2;k++){
      float f=.5f*j,u=t+.06f*k*(1-.77f*f);
      float y=u*(2.8f-3.65f*u)-w*f*f*.91f;
      int id=mb_v(&b,(t3_vec3){2.8f*u+f*w*.72f,y,side*w*f},
           (t3_vec3){7.3f*u-2.8f,2.8f,side*2*f},u,.5f+.5f*side*f,1);
      if(j&&k){
        mb_t(&b,id-3,id-2,id);mb_t(&b,id-3,id,id-1);
        mb_t(&b,id-3,id,id-2);mb_t(&b,id-3,id-1,id);
      }
    }
  }
  return mb_done(&b);
}
