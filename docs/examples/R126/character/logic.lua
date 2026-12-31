if ctx.method=="offer" and not state.used and not ctx.extraSelection then
  return {state={used=true},ops={{op="extraSelection",ap=1}}}
end
