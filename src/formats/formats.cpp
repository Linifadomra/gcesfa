#include "gcesfa/formats/formats.hpp"

#include "gcesfa/formats/audio/ast.hpp"
#include "gcesfa/formats/audio/baa.hpp"
#include "gcesfa/formats/audio/bas.hpp"
#include "gcesfa/formats/audio/bct.hpp"
#include "gcesfa/formats/audio/bme.hpp"
#include "gcesfa/formats/audio/bms.hpp"
#include "gcesfa/formats/audio/brs.hpp"
#include "gcesfa/formats/audio/cit.hpp"
#include "gcesfa/formats/audio/csw.hpp"
#include "gcesfa/formats/audio/ibnk.hpp"
#include "gcesfa/formats/audio/wsys.hpp"
#include "gcesfa/formats/audio/msm.hpp"
#include "gcesfa/formats/audio/pdt.hpp"
#include "gcesfa/formats/archives/rarc.hpp"
#include "gcesfa/formats/archives/tmpk.hpp"
#include "gcesfa/formats/camera/canm.hpp"
#include "gcesfa/formats/effects/jpc.hpp"
#include "gcesfa/formats/j2d/bfn.hpp"
#include "gcesfa/formats/j2d/blo.hpp"
#include "gcesfa/formats/j2d/bmg.hpp"
#include "gcesfa/formats/j2d/bti.hpp"
#include "gcesfa/formats/j3d/bca.hpp"
#include "gcesfa/formats/j3d/bck.hpp"
#include "gcesfa/formats/j3d/blk.hpp"
#include "gcesfa/formats/j3d/bls.hpp"
#include "gcesfa/formats/j3d/bmd.hpp"
#include "gcesfa/formats/j3d/bpk.hpp"
#include "gcesfa/formats/j3d/brk.hpp"
#include "gcesfa/formats/j3d/btk.hpp"
#include "gcesfa/formats/j3d/btp.hpp"
#include "gcesfa/formats/j3d/bva.hpp"
#include "gcesfa/formats/jstudio/stb.hpp"
#include "gcesfa/formats/nw4r/brfnt.hpp"
#include "gcesfa/formats/nw4r/rlyt.hpp"
#include "gcesfa/formats/nw4r/rlan.hpp"
#include "gcesfa/formats/scene/bcsv.hpp"
#include "gcesfa/formats/scene/dzb.hpp"
#include "gcesfa/formats/scene/dzs.hpp"
#include "gcesfa/formats/scene/gst.hpp"
#include "gcesfa/formats/scene/kcl.hpp"
#include "gcesfa/formats/scene/plc.hpp"
#include "gcesfa/formats/bnr.hpp"
#include "gcesfa/formats/tpl.hpp"
#include "gcesfa/formats/thp.hpp"
#include "gcesfa/formats/wiiu/gfx2.hpp"
#include "gcesfa/formats/wiiu/gmx.hpp"

namespace gcesfa::formats {

void RegisterAll(esfa::interface::Registry& registry)
{
    RegisterBti(registry);
    RegisterMsm(registry);
    RegisterPdt(registry);
    RegisterRarc(registry);
    RegisterBlo(registry);
    RegisterBmg(registry);
    RegisterBcsv(registry);
    RegisterDzs(registry);
    RegisterDzb(registry);
    RegisterGst(registry);
    RegisterKcl(registry);
    RegisterPlc(registry);
    RegisterBmd(registry);
    RegisterBck(registry);
    RegisterBtk(registry);
    RegisterBtp(registry);
    RegisterBrk(registry);
    RegisterBpk(registry);
    RegisterBlk(registry);
    RegisterBca(registry);
    RegisterBva(registry);
    RegisterBls(registry);
    RegisterJpc(registry);
    RegisterJpa(registry);
    RegisterBfn(registry);
    RegisterBaa(registry);
    RegisterAst(registry);
    RegisterBas(registry);
    RegisterBct(registry);
    RegisterBme(registry);
    RegisterBms(registry);
    RegisterBrs(registry);
    RegisterCit(registry);
    RegisterCsw(registry);
    RegisterIbnk(registry);
    RegisterWsys(registry);
    RegisterStb(registry);
    RegisterRlyt(registry);
    RegisterBrfnt(registry);
    RegisterRlan(registry);
    RegisterCanm(registry);
    RegisterBnr(registry);
    RegisterTpl(registry);
    RegisterThp(registry);
    RegisterGfx2(registry);
    RegisterTmpk(registry);
    RegisterGmx(registry);
}

} // namespace gcesfa::formats
