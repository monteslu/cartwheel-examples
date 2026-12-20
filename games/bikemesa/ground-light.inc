/* Build a contact and light field over the actual road and bank vertices.
 * Bucket receivers by metre along the course so a prop only visits the
 * nearby strip. All pointers expire before the scene reaches the renderer. */
typedef struct {
  float *p,*rgb,shadow,spill[3];
  int next;
} ground_sample;

static void ground_light(t3_object *root,int first,const track_desc *t) {
  int count=0, bins=(int)t->length+210;
  for(int i=0;i<4;i++)count+=ground_mesh[i]->attributes[T3_ATTR_POSITION]->count;
  int *head=calloc(bins,sizeof *head);
  ground_sample *v=calloc(count+1,sizeof *v);
  if(!head||!v){free(head);free(v);return;}
  int n=0;
  for(int i=0;i<4;i++){
    t3_geometry *g=ground_mesh[i];
    t3_attribute *pos=g->attributes[T3_ATTR_POSITION];
    float *p=pos->array,*rgb=g->attributes[T3_ATTR_COLOR]->array;
    for(int j=0;j<pos->count;j++,p+=3,rgb+=3){
      int k=(int)floorf(p[0])+100;
      if(k<0||k>=bins)continue;
      n++;
      v[n].p=p;v[n].rgb=rgb;v[n].next=head[k];head[k]=n;
    }
  }
  for(int i=first;i<root->child_count;i++){
    t3_object *o=root->children[i];
    if(!still_ok(o))continue;
    t3_mesh *mesh=(t3_mesh *)o;
    t3_geometry *g=mesh->geometry;
    if(!g->has_bounding_box)t3_geometry_compute_bounding_box(g);
    t3_vec3 a=g->bounding_box.min,b=g->bounding_box.max;
    t3_object_update_matrix(o);
    t3_vec3 mid=t3_vec3_apply_mat4((t3_vec3){(a.x+b.x)*.5f,(a.y+b.y)*.5f,(a.z+b.z)*.5f},&o->matrix);
    float w=0,h=0,d=0;
    for(int c=0;c<4;c++){
      t3_vec3 p=t3_vec3_apply_mat4((t3_vec3){c&1?a.x:b.x,c&2?a.y:b.y,b.z},&o->matrix);
      w=fmaxf(w,fabsf(p.x-mid.x));h=fmaxf(h,fabsf(p.y-mid.y));d=fmaxf(d,fabsf(p.z-mid.z));
    }
    /* Exclude whole batches, distant hills and the sky. */
    if(w>12||d>12||mid.z < -65||mid.z>12)continue;
    const t3_material *m=mesh->materials[0];
    float energy=fminf(m->emissive_intensity,3);
    float light[]={m->emissive.r*energy,m->emissive.g*energy,m->emissive.b*energy};
    bool lit=light[0]+light[1]+light[2]>.035f;
    if(!lit&&w+d+h<.55f)continue;
    float reach=lit?9:2.5f;
    int lo=(int)fmaxf(0,mid.x-w-reach+100),hi=(int)fminf(bins-1,mid.x+w+reach+100);
    for(int k=lo;k<=hi;k++)for(int j=head[k];j;j=v[j].next){
      ground_sample *s=v+j;
      float dy=fmaxf(0,fabsf(s->p[1]-mid.y)-h);
      if(dy>reach)continue;
      /* Rounded box signed distance. Contract the footprint under crowns. */
      float x=fabsf(s->p[0]-mid.x)-.76f*w+.22f;
      float z=fabsf(s->p[2]-mid.z)-.76f*d+.22f;
      float dx=fmaxf(x,0),dz=fmaxf(z,0);
      float dist=sqrtf(dx*dx+dz*dz)+fminf(fmaxf(x,z),0)-.22f;
      float ao=(1-cw_smoothstep(-.18f,1.7f,dist))*(1-cw_smoothstep(.1f,2,dy));
      s->shadow=fmaxf(s->shadow,ao*fminf(1,.42f*(w+d+h)));
      if(lit){
        float r=fmaxf(dist,0);
        float power=(1-cw_smoothstep(2,9,r))/(1+.18f*r*r+.11f*dy*dy);
        for(int ch=0;ch<3;ch++)s->spill[ch]=fmaxf(s->spill[ch],power*light[ch]);
      }
    }
  }
  for(int j=1;j<=n;j++)for(int ch=0;ch<3;ch++)
    v[j].rgb[ch]*=1-.63f*v[j].shadow+1.18f*v[j].spill[ch];
  free(head);free(v);
}
