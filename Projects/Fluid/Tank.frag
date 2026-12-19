#version 430 compatibility
layout(binding=0) uniform sampler3D surface;
struct Body {vec4 centre;vec4 motion;vec4 props;};
layout(std430,binding=4) readonly buffer SolidList {Body bodies[];};
uniform vec4 rect,eye,rightV,up,lighting,tool;
uniform int number,field;
out vec4 result;
const vec3 size=vec3(64.,56.,40.);
const vec3 lamp=vec3(-.445,.855,.27);
float sat(float x){return clamp(x,0.,1.);}
float sq(float x){return x*x;}
float noise(vec2 p){return fract(52.982*fract(dot(p,vec2(.06711056,.00583715))));}
float grid(vec2 p,float pitch,float width){
    vec2 d=abs(fract(p/pitch+.5)-.5)*pitch;
    return 1.-smoothstep(.01,width,min(d.x,d.y));
}
vec2 bounds(vec3 p,vec3 d,vec3 lo,vec3 hi){
    vec3 a=(lo-p)/d,b=(hi-p)/d;
    vec3 s=min(a,b),t=max(a,b);
    return vec2(max(max(s.x,s.y),s.z),min(min(t.x,t.y),t.z));
}
vec3 normalBox(vec3 p,vec3 h){
    vec3 x=abs(p)/h;vec3 n=sign(p);
    return x.x>x.y&&x.x>x.z?vec3(n.x,0,0):x.y>x.z?vec3(0,n.y,0):vec3(0,0,n.z);
}
float sdFrame(vec3 p,vec3 h){
    vec3 q=abs(abs(p)-h);
    return min(length(q.xy),min(length(q.xz),length(q.zy)));
}
vec3 env(vec3 d){
    vec3 c=mix(vec3(.011,.035,.086),vec3(.24,.58,.88),smoothstep(-.4,1.,d.y));
    float strip=smoothstep(.96,.998,dot(d,normalize(vec3(-.6,.72,-.5))));
    float rim=pow(max(0.,dot(d,normalize(vec3(.66,.46,-.60)))),23.);
    float bar=exp(-sq((d.y-.43)*28.))*smoothstep(.0,.5,-d.z);
    c+=vec3(.56,.86,1.)*(2.4*strip+.36*rim+1.35*bar);
    c+=vec3(.92,.72,.5)*pow(max(0.,dot(d,lamp)),124.)*2.;
    c+=vec3(.42,.81,.98)*exp(-sq(38.*(d.y+.18)));
    return c;
}
float intersectBody(vec3 p,vec3 d,int i){
    vec3 q=p-bodies[i].centre.xyz;
    float r=bodies[i].centre.w;
    if(bodies[i].motion.w>.5){
        vec2 hit=bounds(q,d,vec3(-r),vec3(r));
        return hit.y>0.&&hit.y>hit.x?max(.0,hit.x):1000.;
    }
    float t=-dot(q,d),disc=t*t-dot(q,q)+r*r;
    if(disc<0.)return 1000.;
    float root=sqrt(disc);
    return t+root>0.?max(0.,t-root):1000.;
}
vec3 shadeBody(vec3 p,vec3 d,int i){
    vec3 q=(p-bodies[i].centre.xyz)/bodies[i].centre.w;
    int mat=int(bodies[i].props.y);
    vec3 n=normalize(q);
    if(bodies[i].motion.w>.5){
        n=normalBox(q,vec3(1.));
        n=normalize(n+4.*sign(q)*max(abs(q)-.91,vec3(0.)));
    }
    vec3 ref=reflect(d,n);
    float l=dot(n,lamp)*.5+.5;
    vec3 tint=mat==0?vec3(.96,.54,.18):mat==1?vec3(.95,.056,.22):
              mat==2?vec3(.60,.41,.91):vec3(1.,.32,.058);
    if(mat==0){
        float line=q.y*39.+4.*sin(8.*q.x+q.z)+sin(5.*q.x);
        tint*=.86+.085*sin(line)+.068*sin(3.3*line);
    }
    if(mat==1||mat==3){
        float stripe=smoothstep(.0,.023,.044-abs(abs(q.y+.29*q.x)-.22));
        tint=mix(tint,vec3(.96,.97,.91),stripe*.88);
    }
    float highlight=pow(max(0.,dot(ref,lamp)),53.);
    vec3 c=tint*(.29+.86*l*l)+env(ref)*(mat==0?.072:.30);
    c+=.7*highlight+vec3(.65,.96,1.)*.52*pow(sat(1.+dot(n,d)),3.);
    return c;
}
vec4 sampleAt(vec3 p){return textureLod(surface,clamp(p/size,vec3(.0),vec3(1.)),0.);}
float density(vec3 p){
    vec4 m=sampleAt(p);
    float spray=smoothstep(lighting.y+.6,lighting.y+3.,p.y);
    return (1.+1.05*spray)*m.x+(.22+.69*spray)*max(0.,min(m.w,1.)-m.x);
}
float smoothD(vec3 p){return sampleAt(p).x;}
vec3 normalWater(vec3 p,vec3 d){
    float k=.57;
    vec3 z=vec3(k,0.,0.);
    vec3 grad=vec3(smoothD(p-z.xyy)-smoothD(p+z.xyy),
                   smoothD(p-z.yxy)-smoothD(p+z.yxy),
                   smoothD(p-z.yyx)-smoothD(p+z.yyx));
    vec3 n=length(grad)<.0001?vec3(0,1,0):normalize(grad);
    if(dot(d,n)>.0)n=-n;
    return n;
}
vec3 tile(vec3 p){
    vec2 x=p.xz-vec2(32.,20.);
    float shade=1.;
    for(int k=0;k<number;k++){
        vec3 c=bodies[k].centre.xyz;
        vec2 offset=p.xz-c.xz+c.y*lamp.xz/lamp.y;
        float r=bodies[k].centre.w+.20*c.y;
        shade*=1.-.62*exp(-dot(offset,offset)/(r*r));
    }
    vec3 c=mix(vec3(.055,.16,.238),vec3(.128,.34,.404),.32+.68*sat(.6-p.z/50.));
    c+=vec3(.23,.454,.56)*grid(x,5.,.098);
    c+=vec3(.19,.33,.38)*grid(x,20.,.16);
    c+=.08*exp(-sq((length(x)-14.35)*4.));
    if(lighting.x>0.){
        float r=length(x);
        float disk=1.-smoothstep(13.5,14.5,r);
        float coils=pow(.5+.5*sin(r*4.4),3.);
        c=mix(c,vec3(.98,.13,.012)*(.46+.74*coils),disk);
        c+=vec3(1.,.28,.024)*exp(-abs(r-14.)*.27)*.52;
    }
    return c*shade;
}
vec3 thermal(float value){
    float q=sat(value);
    return mix(mix(vec3(.08,.19,.75),vec3(.0,.91,.99),sat(q*3.)),
        mix(vec3(.92,.10,.18),vec3(1.,.88,.2),sat(3.*q-2.)),smoothstep(.34,.66,q));
}
void main(){
    vec2 st=(gl_FragCoord.xy-rect.xy-.5*rect.zw)/eye.w;
    vec3 ro=vec3(32,up.w,20)+rightV.xyz*st.x+up.xyz*st.y+eye.xyz*140.;
    vec3 rd=-eye.xyz+vec3(.0000001);
    vec3 colour=vec3(.017,.037,.074)+vec3(.028,.064,.098)*exp(-dot(st,st)*.00053);
    float ground=(-1.3-ro.y)/rd.y;
    vec3 floorPos=ro+ground*rd;
    vec2 plane=floorPos.xz-vec2(32,20);
    float stage=exp(-.00054*dot(plane,plane));
    colour+=vec3(.07,.12,.179)*stage;
    colour+=grid(plane,5.,.078)*stage*vec3(.045,.085,.10);
    vec2 rim=abs(plane)-vec2(32.,20.);
    float nearEdge=max(rim.x,rim.y);
    colour*=1.-.62*exp(-abs(nearEdge)*.205);
    vec2 bottom=bounds(ro,rd,vec3(-.64,-1.3,-.64),vec3(64.64,.0,40.64));
    if(bottom.x<=bottom.y){
        vec3 pos=ro+bottom.x*rd;
        colour=vec3(.068,.132,.196)+vec3(.025,.094,.139)*smoothstep(-1.25,.1,pos.y);
        colour+=vec3(.1,.54,.62)*exp(-abs(pos.y+.35)*11.);
        if(pos.y>-.001)colour=tile(pos);
    }
    vec2 box=bounds(ro,rd,vec3(0),size);
    float tBody=1000.;int body=-1;
    for(int k=0;k<number;k++){
        float t=intersectBody(ro,rd,k);
        if(t<tBody){tBody=t;body=k;}
    }
    if(body>=0)colour=shadeBody(ro+tBody*rd,rd,body);
    if(box.x<box.y&&box.x<tBody){
        float t=box.x;
        bool hit=false;
        for(int k=0;k<305;k++){
            if(t>min(tBody,box.y))break;
            vec3 p=ro+t*rd;
            if(density(p)>.367){hit=true;break;}
            t+=.287;
        }
        if(hit){
            float lo=max(t-.287,box.x),hi=t;
            for(int k=0;k<5;k++){
                float m=.5*(lo+hi);
                if(density(ro+m*rd)>.367)hi=m;else lo=m;
            }
            t=hi;
            vec3 p=ro+t*rd;
            vec4 values=sampleAt(p);
            vec3 n=normalWater(p,rd);
            bool side=t<=box.x+.01;
            if(side)n=normalBox(p-.5*size,.5*size);
            vec3 reflected=reflect(rd,n);
            vec3 bent=refract(rd,n,.7502);
            vec3 d=normalize(mix(rd,bent,side?.11:.31));
            vec2 path=bounds(p,d,vec3(0),size);
            float distance=max(0.,path.y);
            vec3 exitPt=p+d*distance;
            vec3 base=tile(exitPt);
            if(exitPt.y>.01)base=mix(vec3(.042,.14,.24)+base*.44,base,.42);
            float obj=0.;
            for(int i=0;i<number;i++){
                vec3 transmitted=normalize(mix(rd,d,.45));
                float j=intersectBody(p,transmitted,i);
                if(j<distance){base=shadeBody(p+transmitted*j,transmitted,i);distance=j;obj=1.;}
            }
            // Absorption depends on the refracted path through the tank.
            vec3 absorption=exp(-distance*vec3(.051,.019,.012));
            vec3 water=mix(vec3(.011,.235,.45),base,absorption);
            water+=vec3(.009,.046,.088)*sat(p.y/20.);
            if(side){
                water*=.74+.25*sat(p.y/18.);
                water+=vec3(.014,.146,.22)*exp(-abs(p.y-1.)*.27);
            }
            float fresnel=.028+.96*pow(sat(1.+dot(rd,n)),4.);
            vec3 sheen=env(reflected);
            float caustic=abs(n.x+.64*n.z);
            float surf=1.-smoothstep(.07,.45,values.x);
            if(field>0){
                vec3 map=thermal(field==1?values.y/100.:
                   field==2?values.z/118.:.5+(p.y-lighting.y)*.07);
                water=mix(map,water,.14+.66*obj);
            }
            if(obj>.5)water=mix(water,base,.34*exp(-distance*.025));
            colour=mix(water,sheen,.075+fresnel*.66);
            if(!side){
                colour+=vec3(.02,.21,.27)*caustic;
                colour+=vec3(.85,.96,1.)*pow(sat(dot(reflected,lamp)),66.)*1.5;
                colour+=vec3(.23,.39,.47)*surf*sat(values.z/55.);
                float raised=smoothstep(0.,8.,p.y-lighting.y);
                if(raised>0.){
                    // Thin sheets have a lit back face and a dark underside.
                    float shade=sat(.49+.45*dot(n,lamp));
                    float glint=pow(sat(dot(reflected,normalize(vec3(-.51,.75,-.42)))),32.);
                    vec3 sky=env(reflected);
                    vec3 sheet=vec3(.014,.084,.17)+shade*vec3(.032,.28,.45);
                    sheet+=sky*(.26+.52*fresnel);
                    sheet+=vec3(.36,.63,.75)*pow(1.-abs(dot(n,rd)),3.);
                    sheet+=vec3(.56,.79,.84)*glint;
                    sheet+=vec3(.07,.19,.23)*smoothstep(.02,.38,values.x);
                    colour=mix(colour,sheet,raised*.96);
                }
                if(abs(p.y-lighting.y)<1.5&&tool.w>.5){
                    float dist=length(p.xz-tool.xy);
                    colour+=vec3(1.,.81,.21)*exp(-abs(dist-tool.z)*5.);
                }
            }else{
                float line=sat(1.-smoothD(p+vec3(0,.48,0)));
                colour+=vec3(.26,.65,.83)*line;
            }
        }
    }
    // The glass has a rim and four vertical corner seams.
    vec3 halfSize=vec3(32.,lighting.z*.5,20.);
    vec2 glass=bounds(ro,rd,vec3(0),2.*halfSize);
    if(glass.y>glass.x){
        vec3 p=ro+rd*glass.x;
        vec3 back=ro+rd*glass.y;
        float edge=sdFrame(p-halfSize,halfSize);
        float farEdge=sdFrame(back-halfSize,halfSize);
        float line=exp(-edge*5.8);
        colour+=vec3(.36,.69,.85)*(line*.58+.065*exp(-edge*.74));
        if(back.y>lighting.y+.4&&glass.y<tBody)colour+=vec3(.28,.52,.67)*exp(-farEdge*7.)*.63;
        float ticks=abs(fract(p.y/2.+.5)-.5);
        if((p.x<1.35||p.z<1.35)&&p.y<lighting.z-.8)
            colour+=vec3(.42,.72,.87)*(1.-smoothstep(.012,.048,ticks));
        colour+=vec3(.052,.117,.173)*.13;
    }
    colour+=vec3(noise(gl_FragCoord.xy)-.5)/255.;
    result=vec4(colour,1.);
}
