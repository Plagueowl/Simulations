#version 430 compatibility
layout(binding=0) uniform sampler2D velocity;
layout(binding=1) uniform sampler2D dye;
layout(binding=2) uniform sampler2D extra;
uniform vec4 bounds,scale,options;
uniform int field,legend;
out vec4 result;
const vec2 size=vec2(512.,288.);
float hash(vec2 p){
    vec3 x=fract(vec3(p.xyx)*vec3(.1031,.1030,.0973));
    x+=dot(x,x.yzx+33.33);
    return fract((x.x+x.y)*x.z);
}
float noise(vec2 p){
    vec2 s=floor(p),t=fract(p);
    return mix(mix(hash(s),hash(s+vec2(1.,0.)),t.x),
               mix(hash(s+vec2(0.,1.)),hash(s+1.),t.x),t.y);
}
vec3 ramp(float t,vec3 a,vec3 b,vec3 c,vec3 d,vec3 e){
    t=clamp(t,0.,1.)*4.;
    if(t<1.)return mix(a,b,t);
    if(t<2.)return mix(b,c,t-1.);
    return t<3.?mix(c,d,t-2.):mix(d,e,t-3.);
}
vec3 heat(float t){
    return ramp(t,vec3(.052,.135,.56),vec3(.02,.67,.97),vec3(.14,.105,.29),
                  vec3(1.,.27,.123),vec3(1.,.91,.37));
}
vec3 palette(float t){
    if(field==1)return heat(t);
    if(field==3||field==4)return ramp(t,vec3(.22,.93,1.),vec3(.075,.33,.87),
        vec3(.034,.061,.114),vec3(.85,.081,.31),vec3(1.,.88,.405));
    if(field==5||field==6)return ramp(t,vec3(.068,.06,.195),vec3(.39,.14,.67),
        vec3(.085,.42,.856),vec3(.012,.798,.719),vec3(.93,1.,.37));
    return ramp(t,vec3(.025,.052,.115),vec3(.04,.32,.595),vec3(.03,.817,.756),
            vec3(1.,.865,.286),vec3(.997,.183,.13));
}
// A short line integral of fixed noise along instantaneous streamlines.
float streak(vec2 pos){
    float sum=0.;
    for(int i=0;i<2;i++){
        vec2 p=pos;
        for(int j=0;j<11;j++){
            vec2 v=texture(velocity,p).xy;
            float w=length(v);
            vec2 e=v/max(.001,w);
            p+=(i==0?1.:-1.)*.54*e/size;
            sum+=noise(p*size*1.86);
        }
    }
    return sum/22.-.5;
}
vec3 luminous(vec2 uv){
    vec3 ink=max(vec3(0.),texture(dye,uv).rgb);
    float level=max(ink.r,max(ink.g,ink.b));
    vec3 c=ink/max(.0003,level);
    float w=1.-exp(-4.25*level);
    vec3 rgb=pow(c,vec3(1.23))*w;
    float detail=length(vec2(dFdx(w),dFdy(w)))*2.8;
    float fine=length(fwidth(c))*w;
    rgb+=min(.78,detail+.55*fine)*(.32+.72*c);
    rgb+=c*pow(level,.46)*.108;
    return rgb;
}
void main(){
    vec2 uv=(gl_FragCoord.xy-bounds.xy)/bounds.zw;
    if(legend!=0){result=vec4(palette(uv.x),1.);return;}
    vec4 q=texture(velocity,uv);
    vec4 z=texture(extra,uv);
    float speed=length(q.xy);
    float value=0.;
    if(field==1)value=q.z;
    if(field==2)value=speed;
    if(field==3)value=z.w-scale.z;
    if(field==4)value=z.y;
    if(field==5)value=log(max(z.x,1.e-7));
    if(field==6)value=-log(max(z.x,1.e-7));
    if(field==7)value=z.z;
    if(field==8)value=scale.w*(1.-options.w*(q.z-options.z));
    float t=clamp((value-scale.x)/max(.0000001,scale.y-scale.x),0.,1.);
    vec3 rgb=palette(t);
    if(field==0){
        vec3 backdrop=vec3(.014,.037,.083)+vec3(.012,.05,.08)*smoothstep(.0,.075,speed);
        vec3 glow=vec3(0.);
        for(int i=0;i<8;i++){
            float a=float(i)*2.4;
            vec2 d=vec2(cos(a),sin(a))*(2.+1.85*float(i));
            glow+=texture(dye,uv+d/size).rgb;
        }
        rgb=backdrop+luminous(uv)+glow*.032;
    }
    if(options.x>.5){
        float s=streak(uv);
        float strength=smoothstep(.001,.024,speed);
        rgb=rgb*(1.+strength*s*.69)+vec3(.69,.85,1.)*strength*(.36*s+.92*max(0.,s-.066)+.021);
    }
    if(options.y>.5){
        vec2 d=abs(fract(uv*vec2(16.,9.)+.5)-.5)*bounds.zw/vec2(16.,9.);
        rgb=mix(rgb,vec3(.68,.85,1.),.25*(1.-smoothstep(.23,1.25,min(d.x,d.y))));
    }
    float mask=q.w;
    float stripe=mod(gl_FragCoord.x-gl_FragCoord.y,10.);
    vec3 metal=vec3(.108,.16,.24)+vec3(.07)*step(stripe,1.8);
    rgb=mix(rgb,metal,smoothstep(.36,.59,mask));
    rgb+=vec3(.55,.72,.92)*(1.-smoothstep(.05,.44,abs(mask-.5)));
    rgb+=vec3(hash(gl_FragCoord.xy)-.5)*.009;
    result=vec4(rgb,1.);
}
