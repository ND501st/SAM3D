// Inside GroundWar. A staff receives both wings in the same delayed
// situation report as the tip. Never use the live pressure to issue orders.
public:
    static const char* FlankOrder(const Formation& f) {
        using Mode=Formation::Flank;
        switch (f.flank) {
        case Mode::Probe:return "Probe under covering force";
        case Mode::Press:return "Reinforce flank · hold centre";
        case Mode::Secure:return "Restore flank contact";
        default:return "Hold frontage";
        }
    }
private:
    static void StandDown(Formation& f) {
        f.approach=0;f.flank=Formation::Flank::Hold;f.flank_due_h=0.;f.flank_observed_h=-1.;
    }
    double FlankBias(const Axis& x,Side by,int sign) const {
        const auto a=static_cast<std::size_t>(&x-axes_.data());
        const auto& report=Picture(by).axes[a];
        const int j=sign<0?0:1;
        // A defender can turn the less advanced wing. Attackers back the
        // better supported side unless the exposed wing needs reinforcement.
        double bias=0.;
        if (report.observed_h>0. && now_h_-report.observed_h<=6.)
            bias=(by==Side::Ours?-1.:1.)*std::clamp((report.wing_m[j]-report.wing_m[1-j])/800.,-2.,2.);
        for (int index:by==Side::Ours?x.counter:x.first) {
            const auto& peer=forms_[static_cast<std::size_t>(index)];
            if (!peer.spent && peer.approach==sign) bias-=1.2;
        }
        return bias;
    }
    void ReviewFlank(std::size_t fi,const Axis* x,FrontRole role,const airwar::LineOfContact& line) {
        auto& f=forms_[fi];
        if (!x || line.Empty() || x->raid || x->status!=AxisStatus::Attacking || f.spent ||
            f.second || f.attack_stopped || f.unit.state==UnitState::March || f.axis<0 ||
            f.unit.supply<.35 || f.unit.cohesion<.4 || x->crossing_until_h>=0.) {
            StandDown(f);return;
        }
        const auto& report=Picture(Side::Enemy).axes[static_cast<std::size_t>(f.axis)];
        if (report.observed_h<=0. || now_h_-report.observed_h>6. || report.counterattacked) {
            StandDown(f);return;
        }
        if (now_h_<f.flank_due_h || report.observed_h<=f.flank_observed_h) return;
        f.flank_observed_h=report.observed_h;
        const bool screen=role==FrontRole::Cover;
        const bool cautious=role==FrontRole::Noric || role==FrontRole::Territorial;
        int present=0,stalled=0;
        for (const auto& v:hulls_[fi]) if (v.Operational() && v.holding>=0) {
            ++present;
            if (v.blocked || v.fuel<=0. || v.ammo<=0.) ++stalled;
        }
        const bool blocked=4*stalled>=present;
        using Mode=Formation::Flank;
        const double gap=report.depth_m-std::min(report.wing_m[0],report.wing_m[1]);
        if (gap>.35*x->half_width_m && std::abs(report.wing_m[0]-report.wing_m[1])>250.) {
            f.approach=report.wing_m[0]<report.wing_m[1]?-1:1;
            f.flank=Mode::Secure;
        } else if (!screen && !blocked && f.flank==Mode::Probe && report.pace_km_day>(cautious?6.:2.)) {
            f.flank=Mode::Press;
        } else if (f.flank!=Mode::Press || blocked || report.pace_km_day<=0.) {
            f.approach=0;
            f.approach=PickShoulder(*x,Side::Enemy,FormationTrack(fi).start,line);
            f.flank=Mode::Probe;
        }
        f.flank_due_h=now_h_+(cautious?4.:role==FrontRole::Pact?3.:2.);
    }
    bool CanRegroup(const Axis& x,int j,const airwar::LineOfContact& line) const {
        const auto station=std::clamp(x.along_m+(j?1.:-1.)*.75*x.half_width_m,0.,line.Length());
        const auto centre=line.PointAt(station)+line.InwardNormal(station)*x.wing_m[j];
        for (int index:x.first) {
            const auto i=static_cast<std::size_t>(index);
            if (forms_[i].spent || forms_[i].unit.supply<.4) continue;
            for (const auto& v:hulls_[i]) if (v.Operational() && v.holding>=0 && !v.blocked &&
                v.ammo>0. && v.fuel>0. && (v.pos-centre).HorizontalLength()<2000.) return true;
        }
        return false;
    }
