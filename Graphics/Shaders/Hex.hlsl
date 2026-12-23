Texture2D<float2> swellMap : register(t0);
Texture2D<float2> rippleMap : register(t1);
Texture2D<float4> terrainFrame : register(t2);
Texture2D<float4> landAtlas : register(t3);
Texture2D<float4> mirrorFrame : register(t4);
SamplerState wrapLinear : register(s0);
SamplerState clampLinear : register(s1);
cbuffer View : register(b0) {
    float c,s,p,t;
    float kx,ky,grid,radius;
    float selQ,selR,depthScale,waterPass;
    float2 focus,meshSize;
    float seconds; float surfGain,sunGain,density;
    float distortion,normalGain; float inspectBed,reservedView;
};
struct Output {
    float4 position : SV_Position;
    float2 world : TEXCOORD0;
    float2 heights : TEXCOORD1;
    float4 tint : COLOR0;
};
Output VS(float3 position:POSITION,float4 tint:COLOR0) {
    float2 levels=float2(position.z,.7);
    float3 v=position;
    if(waterPass<-.5) v.z=1.4-v.z;
    if(waterPass>.5) v.z=.7;
    if(waterPass>.5){
        SeaOffset motion=displacement(v.x,v.y,seconds,levels.y-levels.x);
        v+=float3(motion.x,motion.y,motion.z);
        levels.y+=motion.z;
    }
    Output o;
    float2 delta=v.xy-focus;
    float x=c*delta.x-s*delta.y, d=s*delta.x+c*delta.y;
    o.position=float4(kx*x,ky*(t*v.z-p*d),.5-(t*d+p*v.z)*depthScale,1);
    o.tint=tint; o.world=v.xy; o.heights=levels;
    return o;
}
static const float root3=1.73205080757;
float3 cellAt(float2 world){
    float r=world.y/1.5, q=world.x/root3-.5*r;
    float3 cube=float3(q,r,-q-r);
    float3 cell=floor(cube+.5);
    float3 diff=abs(cell-cube);
    if(diff.x>diff.y && diff.x>diff.z) cell.x=-cell.y-cell.z;
    else if(diff.y>diff.z) cell.y=-cell.x-cell.z;
    cell.z=-cell.x-cell.y;
    return cell;
}
float insideMap(float3 cell){
    return radius+.5-max(max(abs(cell.x),abs(cell.y)),abs(cell.z));
}
float4 PS(Output i):SV_Target {
    float3 cell=cellAt(i.world);
    float2 local=i.world-float2(root3*(cell.x+.5*cell.y),1.5*cell.y);
    float2 normal=abs(local.x)>.5*abs(local.x)+.8660254*abs(local.y)
        ? float2(1,0) : float2(local.x<0 ? -.5 : .5,local.y<0 ? -.8660254 : .8660254);
    float dist=.8660254-abs(dot(normal,local));
    float2 grad=float2(dot(ddx(i.world),normal),dot(ddy(i.world),normal));
    float width=max(length(grad),.000001);
    clip(insideMap(cell));
    float depth=i.heights.y-i.heights.x;
    float footprint=max(length(ddx(i.world)),length(ddy(i.world)));
    float alpha=1;
    float3 color;
    if(waterPass>.5){
        float4 origin=terrainFrame.Load(int3(int2(i.position.xy),0));
        if(origin.a<.01) origin=float4(25./255.,49./255.,81./255.,packBedDepth(1.37));
        depth=localDepth(depth,unpackBedDepth(origin.a));
        SeaUV uvSea=rippleUV(i.world.x,i.world.y,seconds);
        float2 n=0;
        [branch] if(footprint<.19){
            float2 a=(swellMap.SampleLevel(wrapLinear,float2(uvSea.u,uvSea.v),0)*255.-128.)/127.;
            n=a*macroWeight(footprint);
        }
        [branch] if(footprint<.072){
            float2 b=(rippleMap.SampleLevel(wrapLinear,float2(uvSea.s,uvSea.t),0)*255.-128.)/127.;
            n+=b*microWeight(footprint);
        }
        n*=normalGain*smoothstep(.0,.14,depth);
        uint w,h;
        terrainFrame.GetDimensions(w,h);
        float2 uv=i.position.xy/float2(w,h);
        float2 bend=float2(kx*(c*n.x-s*n.y),ky*p*(s*n.x+c*n.y));
        SeaColor sea=shadeSea(i.world.x,i.world.y,seconds,depth,s*t,c*t,p,
            footprint,surfGain,sunGain,density,n.x,n.y);
        float3 water=float3(sea.r,sea.g,sea.b);
        color=water;
        [branch] if(sea.a<.999){
            float2 shifted=uv+bend*distortion*.85*saturate(depth);
            float4 sampleBed=terrainFrame.SampleLevel(clampLinear,shifted,0);
            // Decode both depths before rejecting samples across foreground silhouettes.
            if(sampleBed.a<.01) sampleBed=float4(25./255.,49./255.,81./255.,packBedDepth(1.37));
            float valid=smoothstep(.01,.08,unpackBedDepth(sampleBed.a))
                       *(1.-smoothstep(.065,.18,abs(unpackBedDepth(sampleBed.a)-unpackBedDepth(origin.a))));
            if(any(shifted<0)||any(shifted>1)) valid=0;
            color=lerp(lerp(origin.rgb,sampleBed.rgb,valid),water,sea.a);
        }
        float4 mirror=mirrorFrame.SampleLevel(clampLinear,uv+bend*float2(.33,.69),0);
        color=lerp(color,mirror.rgb,reflectedWeight(p,depth,mirror.a));
    }else{
        float mat=round(i.tint.a*255.);
        // Hide the underside of the map in normal view at grazing angles.
        if(inspectBed<.5 && depth>.45)
            clip(insideMap(cellAt(i.world+float2(s,c)*(t*depth/p))));
        if(waterPass<-.5) clip(-depth);
        if(mat>.5){
            color=i.tint.rgb*surfaceDetail(i.world.x,i.world.y,i.heights.x,mat);
        }else{
            float2 tc=.5+i.world/(2.*meshSize.y);
            color=landAtlas.SampleLevel(clampLinear,tc,0).rgb;
        }
        if(waterPass<-.5) return float4(color,1);
        if(depth>0 && inspectBed<.5) return float4(color,packBedDepth(depth));
        if(depth>0){
            BottomRGB bed=inspectFloor(color.r,color.g,color.b,i.world.x,i.world.y,depth,seconds);
            color=lerp(color,float3(bed.r,bed.g,bed.b),smoothstep(.0,.13,depth));
        }
    }
    uint viewWidth,viewHeight;
    terrainFrame.GetDimensions(viewWidth,viewHeight);
    color=lerp(color,float3(157.,185.,217.)/255.,seaHaze(i.position.y/viewHeight,p));
    float gridLine=1.0-smoothstep(.014,.014+width,dist);
    color*=1.0-grid*gridLine*.18;
    if(all(cell.xy==float2(selQ,selR))){
        float rim=1.0-smoothstep(.058,.058+width,dist);
        color=lerp(color,float3(.96,.67,.23),.19+rim*.68);
    }
    return float4(color,alpha);
}
