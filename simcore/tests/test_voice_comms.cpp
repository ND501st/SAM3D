// The crews' voice paths and the battery's nets (docs/crew/12_COMMUNICATIONS.md): headsets and boxes (voice_comms.hpp),
// the radio data, jamming, the spare frequency, radio silence and lines (radio_nets.hpp), the talk tables
// (talk_tables.hpp), and what the PU-12M and the Osa do with them (scenario_runner.hpp).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "simcore/battery_link.hpp"
#include "simcore/radio_nets.hpp"
#include "simcore/scenario.hpp"
#include "simcore/scenario_runner.hpp"
#include "simcore/talk_tables.hpp"
#include "simcore/voice_comms.hpp"
#include "test_framework.hpp"

using namespace simcore;

namespace {

const std::string kData = SIMCORE_DATA_DIR;

std::string ReadFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

std::string ReplaceOnce(std::string s, const std::string& from, const std::string& to) {
    const std::size_t at = s.find(from);
    if (at != std::string::npos) s.replace(at, from.size(), to);
    return s;
}

std::unique_ptr<ScenarioRunner> LoadText(const std::string& text) {
    ScenarioDef def;
    ConsoleData console;
    std::string error;
    if (!LoadScenario(text, kData, def, console, &error)) {
        std::printf("    %s\n", error.c_str());
        return nullptr;
    }
    return std::make_unique<ScenarioRunner>(std::move(def), std::move(console));
}

// The deployed battery (data/scenarios/pu12m_battery.json), with something put into its radio data.
std::unique_ptr<ScenarioRunner> PostBattery(const std::string& radio_data_extra = std::string(), const std::string& own_unit_extra = std::string()) {
    std::string t = ReadFile(kData + "/scenarios/pu12m_battery.json");
    if (!radio_data_extra.empty()) t = ReplaceOnce(t, "\"comms\": \"gameplay/comms.json\",", "\"comms\": \"gameplay/comms.json\", " + radio_data_extra + ",");
    if (!own_unit_extra.empty()) t = ReplaceOnce(t, "\"own_unit\": {", "\"own_unit\": { " + own_unit_extra + ",");
    return LoadText(t);
}

void Steps(ScenarioRunner& r, double seconds) {
    for (double t = 0.0; t < seconds - 1e-9 && !r.Finished(); t += 0.1) r.Step(0.1);
}

bool LogHas(const ScenarioRunner& r, const std::string& net, const std::string& text, const std::string& heard_at = std::string()) {
    for (const ScenarioRunner::RadioMessage& m : r.RadioLog()) {
        if (m.net == net && m.text.find(text) != std::string::npos && (heard_at.empty() || m.HeardAt(heard_at))) return true;
    }
    return false;
}

}  // namespace

SC_TEST("voice: the PU-12M's boxes: a seat hears a set only through its headset and box; the plotter's is PVS-1") {
    std::unique_ptr<ScenarioRunner> r = PostBattery();
    SC_EXPECT(r != nullptr && r->Voice() != nullptr);
    if (!r || r->Voice() == nullptr) return;
    Steps(*r, 1.0);
    const VoiceComms& v = *r->Voice();
    // The watch on deployment: the radiotelephonist on РСТ-1 (the air picture), the commander's RTK-1 talking on РСТ-4
    // (the battery) and hearing РСТ-3 (the regiment) besides, the squad leader on РСТ-2, the driver on ВС.
    SC_EXPECT(v.HearsSet("radio_operator", "fug1") && !v.HearsSet("radio_operator", "fug4"));
    SC_EXPECT(v.HearsSet("battery_commander", "fug4") && v.HearsSet("battery_commander", "fug3") && v.TalksOnSet("battery_commander", "fug4"));
    SC_EXPECT(v.HearsSet("squad_leader", "fug2") && v.HearsIntercom("driver") && !v.HearsSet("driver", "fug1"));
    // A PVS box on a set still hears the intercom (one shared intercom net). The plotter's headset is a second one on
    // PVS-1 (SAM3D's choice): he hears FuG-1 as the radiotelephonist does.
    SC_EXPECT(v.HearsIntercom("radio_operator") && !v.Unboxed("operator") && v.HearsIntercom("operator") && v.HearsSet("operator", "fug1"));
    SC_EXPECT(r->SeatHearsNet("radio_operator", "air_picture") && r->SeatHearsNet("operator", "air_picture"));
    // His headset off: the radiotelephonist still hears the net, he doesn't.
    r->Console().panel.Set("headset.operator", 0);
    Steps(*r, 0.2);
    SC_EXPECT(r->SeatHearsNet("radio_operator", "air_picture") && !r->SeatHearsNet("operator", "air_picture"));
    r->Console().panel.Set("headset.operator", 1);
    // The headset off: nothing but the cabin.
    r->Console().panel.Set("headset.radio_operator", 0);
    Steps(*r, 0.2);
    SC_EXPECT(!r->Voice()->HearsSet("radio_operator", "fug1") && !r->Voice()->HearsIntercom("radio_operator"));
    SC_EXPECT(r->Voice()->WhyNot("radio_operator", "fug1") == "the headset is not on");
    // The RTK-1 switched off: the commander's box is dead.
    r->Console().panel.Set("rtk1.power", 0);
    Steps(*r, 0.2);
    SC_EXPECT(!r->Voice()->OnBox("battery_commander"));
}

SC_TEST("voice: the Osa's R-124: A-1 on the radio keeps the intercom; A-2 on the radio leaves it but hears the call; A-1 off, no intercom") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/osa_practice.json", kData, def, console, &e));
    ScenarioRunner r(std::move(def), std::move(console));
    Steps(r, 1.0);
    SC_EXPECT(r.Voice() != nullptr);
    if (r.Voice() == nullptr) return;
    SC_EXPECT(r.Voice()->HearsIntercom("commander") && r.Voice()->HearsSet("commander", "left"));  // A-1 on Р-123, the left set
    r.Console().panel.Set("intercom.a2", 2);  // the deputy on the radio (Р-123)
    Steps(r, 0.2);
    SC_EXPECT(!r.Voice()->HearsIntercom("deputy_commander") && r.Voice()->HearsCall("deputy_commander") &&
              r.Voice()->HearsSet("deputy_commander", "left"));
    SC_EXPECT(r.Voice()->HearsIntercom("senior_operator") && !r.Voice()->HearsSet("senior_operator", "left"));
    r.Console().panel.Set("intercom.a1", 0);  // ВЫКЛ: the intercom is off
    Steps(r, 1.0);
    SC_EXPECT(!r.Voice()->Powered() && !r.Voice()->HearsCall("deputy_commander"));
}

SC_TEST("radio nets: scheduled changes, the main station's order, jamming that a spot jammer follows, direction finding, silence") {
    RadioDataDef d;
    RadioNetDef battery;
    battery.id = "battery";
    battery.set = "fug4";
    battery.frequencies_mhz = {44.0, 42.2};
    battery.exempt = true;
    battery.changes = {{600.0, 2}};
    RadioNetDef regiment;
    regiment.id = "regiment";
    regiment.main = "regiment";
    regiment.frequencies_mhz = {31.5, 34.2};
    regiment.orders = {{100.0, 2}};
    d.nets = {battery, regiment};
    JammingDef spot;
    spot.nets = {"battery"};
    spot.spot = true;
    spot.strong = true;
    spot.from_s = 50.0;
    spot.to_s = 2000.0;
    spot.follow_s = 120.0;
    JammingDef weak;
    weak.band_lo_mhz = 30.0;
    weak.band_hi_mhz = 32.0;
    weak.strong = false;
    weak.from_s = 0.0;
    weak.to_s = 90.0;
    d.jamming = {spot, weak};
    d.jamming_follows_df = true;
    d.df_jam_s = 300.0;
    d.present = true;
    CommsTuning tu;
    RadioNets n(d, tu, 7u);
    // The weak barrage on 30-32 MHz: the regiment's working frequency is in it; about weak_jam_loss of messages lost.
    n.Step(1.0);
    SC_EXPECT(n.Jam("regiment", 1.0) == 1 && n.Jam("battery", 1.0) == 0);
    int got = 0;
    for (int i = 0; i < 1000; ++i) got += n.GetsThrough("regiment", 1.0) ? 1 : 0;
    SC_EXPECT(got > 500 && got < 700);
    // The spot jammer finds the battery net on no. 1 at 50 s.
    n.Step(60.0);
    SC_EXPECT(n.Jam("battery", 60.0) == 2 && !n.GetsThrough("battery", 60.0, true));
    // The regiment orders its spare at 100 s: due as an order (said on air).
    const std::vector<RadioNets::Due> due = n.Step(100.0);
    SC_EXPECT(due.size() == 1 && due[0].net == "regiment" && due[0].to == 2 && due[0].ordered);
    SC_EXPECT(n.Current("regiment") == 2 && n.Jam("regiment", 100.0) == 0);  // off the barrage's band
    // The battery net to its spare: free of the spot jammer until it follows (120 s).
    SC_EXPECT(n.MoveTo("battery", 2, 200.0, "test") && n.Jam("battery", 200.0) == 0);
    n.Step(201.0);
    SC_EXPECT(n.Jam("battery", 201.0) == 0);
    n.Step(330.0);
    SC_EXPECT(n.Jam("battery", 330.0) == 2);  // it has found no. 2
    // A member that missed the order is off the net; its clock finds the net after 5 min.
    RadioNets::Member& m = n.MemberOf("battery", "22");
    m.on = 1;
    m.lost_s = 200.0;
    SC_EXPECT(!n.MemberOnNet("battery", "22"));
    SC_EXPECT(n.StepMember("battery", "22", 300.0).empty());
    SC_EXPECT(n.StepMember("battery", "22", 501.0).find("finds the net") != std::string::npos && n.MemberOnNet("battery", "22"));
    // Direction finding: 30 s on air within the window fixes the regiment's net and draws a jammer onto it.
    for (int i = 0; i < 8; ++i) n.Transmitted("regiment", 400.0 + i * 10.0, 4.0);
    n.Step(480.0);
    SC_EXPECT(n.Fixed("regiment"));
    n.Step(480.0 + tu.df_reaction_s + 1.0);
    SC_EXPECT(n.Jam("regiment", 480.0 + tu.df_reaction_s + 1.0) == 2);
    // Silence: a transmission on a net that is not exempt breaks it; the battery net (exempt) does not.
    n.SetSilence(true, 700.0, "test");
    SC_EXPECT(!n.Open("regiment") && n.Open("battery"));
    SC_EXPECT(n.Transmitted("regiment", 701.0, 2.0) && !n.Transmitted("battery", 702.0, 2.0) && n.Violations() == 1);
}

SC_TEST("talk tables: ПТ-1 and ПТ-2 load; a group decodes; an ASPD-U command has its group; the game values load") {
    TalkTables t;
    std::string e;
    SC_EXPECT(LoadTalkTablesFile(kData + "/command/talk_tables.json", t, &e));
    if (!e.empty()) std::printf("    %s\n", e.c_str());
    const TalkTable* in = nullptr;
    const TalkEntry* x = t.Decode("143", &in);
    SC_EXPECT(x != nullptr && in != nullptr && in->name_ru == "ПТ-1" && x->effect == "readiness");
    SC_EXPECT(t.ByAspd(20) != nullptr && t.ByAspd(20)->code == "214");
    SC_EXPECT(t.ByEffect("air_warning") != nullptr && t.ByEffect("air_warning")->code == "333");
    CommsTuning tu;
    SC_EXPECT(LoadCommsTuningFile(kData + "/gameplay/comms.json", tu, &e));
    SC_EXPECT_NEAR(tu.both_frequencies_s, 300.0, 1e-9);
    SC_EXPECT_NEAR(tu.warn_covered_m, 60000.0, 1e-9);
}

SC_TEST("post: the plotter hears FuG-1 on PVS-1 and writes the board himself; the radiotelephonist writes the journal") {
    std::string t = ReadFile(kData + "/scenarios/pu12m_deploy.json");
    t = ReplaceOnce(t, "\"inputs\": { \"vehicle_stopped\": true }", "\"inputs\": { \"vehicle_stopped\": true }, \"readiness\": \"deployed\"");
    std::unique_ptr<ScenarioRunner> r = LoadText(t);
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 90.0);
    SC_EXPECT(r->Board()->Marks().size() >= 1);
    // Heard on FuG-1 by both men on PVS-1; nobody reads it out (docs/research/PLOTTING_BOARD_2026-10.md).
    SC_EXPECT(LogHas(*r, "air picture", "square", "radio_operator") && LogHas(*r, "air picture", "square", "operator"));
    SC_EXPECT(!LogHas(*r, "cabin", "square") && !LogHas(*r, "intercom", "square"));
    // The radiotelephonist wrote what he heard into the journal, the time first; the page shows it.
    bool air = false;
    for (const RadioJournalEntry& e : r->Journal().Legible(r->Time())) air = air || (e.number > 0 && e.net == "air picture");
    SC_EXPECT(air);
    bool on_page = false;
    for (const std::string& line : r->DocumentText("radio_journal")) on_page = on_page || line.find("square") != std::string::npos;
    SC_EXPECT(on_page);
    // The plotter's headset off: he hears nothing, the radiotelephonist writes it, and the plotter reads it off the page.
    std::string t3 = ReplaceOnce(t, "\"readiness\": \"deployed\"", "\"readiness\": \"deployed\", \"controls\": { \"headset.operator\": 0 }");
    std::unique_ptr<ScenarioRunner> j = LoadText(t3);
    SC_EXPECT(j != nullptr);
    if (!j) return;
    Steps(*j, 90.0);
    SC_EXPECT(j->Board()->Marks().size() >= 1 && !LogHas(*j, "air picture", "square", "operator"));
    SC_EXPECT(!LogHas(*j, "cabin", "square") && !LogHas(*j, "intercom", "square"));
    // PVS-1 left on ВС: nobody hears the net, nothing reaches the board.
    std::string t2 = ReplaceOnce(t, "\"readiness\": \"deployed\"", "\"readiness\": \"deployed\", \"controls\": { \"intercom.pvs1\": 0 }");
    std::unique_ptr<ScenarioRunner> q = LoadText(t2);
    SC_EXPECT(q != nullptr);
    if (!q) return;
    Steps(*q, 90.0);
    SC_EXPECT(q->Board()->Marks().empty() && q->Post()->Held().empty() && q->Post()->Heard().empty());
}

SC_TEST("journal: dictation: the message's words printed, its digit groups boxes; what he writes is what the page says") {
    RadioJournal j;
    j.Heard(10.0, "air picture", "Regiment", "0012: square 4173, 89, height 32, minute 14", 12);
    j.Heard(12.0, "air picture", "Regiment", "0013: square 4182, 89, height 40, minute 14", 13);
    SC_EXPECT(j.BeginDraft(11.0) && j.Draft() != nullptr && j.Busy(11.0));
    SC_EXPECT(j.Draft()->said.size() == 5u && j.Draft()->Line(false) == "____: square ____, __, height __, minute __");
    for (char c : std::string("0012")) j.Type(c);  // a full box moves the pencil on
    SC_EXPECT(j.Draft()->box == 1u);
    for (char c : std::string("415")) j.Type(c);
    j.Rub();
    for (char c : std::string("74893214")) j.Type(c);  // the square's last digit written 4, not 3
    SC_EXPECT(j.Draft()->Line(false) == "0012: square 4174, 89, height 32, minute 14");
    SC_EXPECT(j.Finish(20.0, false) && j.Draft() == nullptr);
    const RadioJournalEntry& e = j.Written().back();
    SC_EXPECT(e.text == "0012: square 4174, 89, height 32, minute 14" && e.said != e.text && e.by_hand && e.number == 12);
    SC_EXPECT(e.digits == 14 && e.digits_right == 13);
    // The short form: the number and the time only (rrs_1986 art. 154).
    SC_EXPECT(j.BeginDraft(21.0));
    for (char c : std::string("0013")) j.Type(c);
    SC_EXPECT(j.Finish(24.0, true));
    SC_EXPECT(j.Written().back().brief && j.Written().back().text == "0013 — кратко" && j.Written().back().digits == 4);
    // An NPC's slip: one digit of the message written wrong.
    j.Heard(30.0, "regiment net", "Тополь", "620 620", 0);
    SC_EXPECT(j.WriteNext(30.0, 5.0, 2));
    int differ = 0;
    for (std::size_t i = 0; i < j.Written().back().text.size(); ++i) differ += j.Written().back().text[i] != j.Written().back().said[i] ? 1 : 0;
    SC_EXPECT(differ == 1 && j.Legible(31.0).size() == 2u && j.Legible(35.0).size() == 3u);
    // A message he never writes is gone; one he left half-written is not.
    j.Heard(40.0, "air picture", "Regiment", "0014: square 4191, 89, height 20, minute 15", 14);
    j.Heard(41.0, "air picture", "Regiment", "0015: square 4192, 89, height 20, minute 15", 15);
    SC_EXPECT(j.BeginDraft(42.0));
    j.Forget(80.0, 30.0);
    SC_EXPECT(j.Forgotten() == 1 && j.Draft() != nullptr && j.Waiting().empty());
}

SC_TEST("journal: the recent page is found without reading the whole war's: a message written late, the first entry that may be recent, the newest report") {
    RadioJournal j;
    const double heard[] = {10.0, 50.0, 30.0, 70.0};  // the third heard before the second, written after it
    for (int i = 0; i < 4; ++i) {
        j.Heard(heard[i], "air picture", "Regiment", "00" + std::to_string(20 + i) + ": square 4173", 20 + i);
        SC_EXPECT(j.WriteNext(100.0 + 10.0 * i, 1.0));  // on the page at 101, 111, 121, 131
    }
    SC_EXPECT(j.FirstHeardSince(0.0) == 0u && j.FirstHeardSince(20.0) == 1u && j.FirstHeardSince(40.0) == 1u);
    SC_EXPECT(j.FirstHeardSince(60.0) == 3u && j.FirstHeardSince(80.0) == 4u);
    for (double since : {0.0, 25.0, 45.0, 65.0, 90.0}) {  // every entry before it was heard earlier
        for (std::size_t i = 0; i < j.FirstHeardSince(since); ++i) SC_EXPECT(j.Written()[i].heard_s < since);
    }
    SC_EXPECT(j.AirReport(22, 25.0, 200.0) != nullptr && j.AirReport(22, 31.0, 200.0) == nullptr);  // the late one
    SC_EXPECT(j.AirReport(23, 0.0, 130.0) == nullptr && j.AirReport(23, 0.0, 131.0) != nullptr);    // legible at 131
    SC_EXPECT(!j.AnyByHand());
    // the page: the newest rows of what is legible, as before
    for (double t : {50.0, 105.0, 125.0, 200.0}) {
        for (std::size_t rows : {0u, 1u, 3u, 10u}) {
            const std::vector<RadioJournalEntry> legible = j.Legible(t);
            const std::vector<std::string> page = j.Page(t, rows);
            const std::size_t shown = std::min(rows, legible.size());
            SC_EXPECT(page.size() == 2u + shown + (legible.empty() ? 1u : 0u));
            if (shown > 0) SC_EXPECT(page.back().find(legible.back().text) != std::string::npos);
            if (shown > 1) SC_EXPECT(page[2].find(legible[legible.size() - shown].text) != std::string::npos);
        }
    }
    j.Heard(140.0, "air picture", "Regiment", "0030: square 4173", 30);
    SC_EXPECT(j.BeginDraft(140.0) && j.Finish(141.0, true) && j.AnyByHand());
}

SC_TEST("post: a player radiotelephonist takes reports down by hand; a wrong digit on the page is a wrong track on the board") {
    std::string t = ReadFile(kData + "/scenarios/pu12m_deploy.json");
    // The plotter's headset off: every report reaches the board through the page.
    t = ReplaceOnce(t, "\"inputs\": { \"vehicle_stopped\": true }",
                    "\"inputs\": { \"vehicle_stopped\": true }, \"readiness\": \"deployed\", \"controls\": { \"headset.operator\": 0 }");
    std::unique_ptr<ScenarioRunner> r = LoadText(t);
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(r->TakeSeat("radio_operator", "Player"));
    SC_EXPECT(!r->JournalBegin("operator"));  // the journal is his
    int written_number = 0;
    for (int i = 0; i < 120 && written_number == 0; ++i) {
        Steps(*r, 1.0);
        if (!r->JournalBegin("radio_operator")) continue;
        const JournalDraft d = *r->Journal().Draft();
        for (std::size_t b = 0; b < d.said.size(); ++b) {
            std::string g = d.said[b];
            // An air report: its number written with the last digit wrong.
            if (b == 0 && d.message.said_number > 0) g.back() = static_cast<char>('0' + (g.back() - '0' + 5) % 10);
            for (char c : g) r->JournalType("radio_operator", c);
        }
        SC_EXPECT(r->JournalFinish("radio_operator", false));
        if (d.message.said_number > 0) written_number = r->Journal().Written().back().number;
    }
    SC_EXPECT(written_number > 0);
    Steps(*r, 20.0);
    // The NPC plotter wrote it as the page has it: a track under the written number, of no aircraft.
    bool ghost = false;
    for (const BoardMark& m : r->Board()->Marks()) ghost = ghost || (m.number == written_number && m.target_id.compare(0, 8, "journal:") == 0);
    SC_EXPECT(ghost);
    SC_EXPECT(r->Debrief().find("as the page had it wrong") != std::string::npos);
}

SC_TEST("post: a player plotter off FuG-1: the radiotelephonist reads him the report from the journal; the page gives the number") {
    std::string t = ReadFile(kData + "/scenarios/pu12m_deploy.json");
    t = ReplaceOnce(t, "\"inputs\": { \"vehicle_stopped\": true }",
                    "\"inputs\": { \"vehicle_stopped\": true }, \"readiness\": \"deployed\", \"controls\": { \"headset.operator\": 0 }");
    std::unique_ptr<ScenarioRunner> r = LoadText(t);
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(r->TakeSeat("operator", "Player"));
    Steps(*r, 60.0);
    // Heard by the radiotelephonist alone; written first, then read aloud from the page (the fallback, pvo_bu_x_1984 art. 23).
    SC_EXPECT(LogHas(*r, "air picture", "square", "radio_operator") && !LogHas(*r, "air picture", "square", "operator"));
    SC_EXPECT(!r->Journal().Legible(r->Time()).empty());
    SC_EXPECT(LogHas(*r, "intercom", "square", "operator") || LogHas(*r, "cabin", "square", "operator"));
    // What he can write: the read-out ones, and any on the page not yet on the board.
    const std::vector<int> numbers = r->PlotterReportNumbers();
    SC_EXPECT(!numbers.empty());
    if (!numbers.empty()) SC_EXPECT(r->PlayerPlot(numbers.front()));
    // The Osa: a seat's check-in names its number; without the headset he can't say it on the intercom.
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/school_operator.json", kData, def, console, &e));
    ScenarioRunner o(std::move(def), std::move(console));
    SC_EXPECT(o.TakeSeat("operator", "Player"));
    const std::pair<std::string, std::string> w = o.ReportWords("operator", "seat_ready");
    SC_EXPECT(w.first == "Третий готов!" && w.second == "Seat 3 ready!");
    SC_EXPECT(!o.PlayerSay("operator", "seat_ready"));  // the lesson's scenario starts with the headset off
    o.SeatSet("operator", "headset.operator", 1);
    o.Step(0.1);
    SC_EXPECT(o.PlayerSay("operator", "seat_ready"));
}

SC_TEST("post: a player commander designates only with the RTK-1 talking on РСТ-4, and is told why not") {
    std::unique_ptr<ScenarioRunner> r = PostBattery();
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(r->TakeSeat("battery_commander", "Player"));
    Steps(*r, 140.0);
    int number = 0;
    for (const BoardMark& m : r->Board()->Marks()) {
        if (m.target_id == "t1") number = m.number;
    }
    SC_EXPECT(number > 0);
    r->PlayerSet("rtk1.channel", 0);  // the intercom
    Steps(*r, 0.2);
    SC_EXPECT(!r->DesignateBatteryTarget("22", number));
    SC_EXPECT(r->LastRefusal().find("РТК-1") != std::string::npos);
    r->PlayerSet("rtk1.channel", 4);  // РСТ-4: the battery net
    Steps(*r, 0.2);
    SC_EXPECT(r->DesignateBatteryTarget("22", number));
}

SC_TEST("post: jammed out, the NPC commander takes the battery net to its spare; the radiotelephonist turns FuG-4; targets go on") {
    std::unique_ptr<ScenarioRunner> r = PostBattery(
        "\"jamming\": [ { \"nets\": [\"battery\"], \"from_s\": 60, \"to_s\": 3000, \"strength\": \"strong\", \"kind\": \"spot\", \"follow_s\": -1 } ]");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 240.0);
    const std::string d = r->Debrief();
    SC_EXPECT(d.find("jamming recognised") != std::string::npos);
    SC_EXPECT(r->Nets() != nullptr && r->Nets()->Current("battery") == 2);
    SC_EXPECT(r->Console().panel.Get("radio.fug4.preset") == 1);  // ФИКСИР. 2
    SC_EXPECT(LogHas(*r, "battery net", "620. 620"));
    Steps(*r, 200.0);
    SC_EXPECT(r->DesignationsMade() >= 1 && r->ReadbacksHeard() >= 1);
}

SC_TEST("post: the regiment's radio silence, heard on the R-111: the NPC radiotelephonist puts it on duty reception") {
    std::unique_ptr<ScenarioRunner> r = PostBattery("\"silence_orders\": [ { \"at_s\": 30, \"on\": true } ]");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 90.0);
    SC_EXPECT(r->Nets()->Silence());
    SC_EXPECT(LogHas(*r, "regiment net", "611. 611"));
    SC_EXPECT(r->Console().panel.Get("radio.fug3.mode") == 1);  // ДЕЖ. ПР.
}

SC_TEST("post: the battery net barrage-jammed, a line laid to a launcher: the NPC commander designates by line") {
    std::unique_ptr<ScenarioRunner> r = PostBattery(
        "\"jamming\": [ { \"band_mhz\": [37, 52], \"from_s\": 0, \"to_s\": 3000, \"strength\": \"strong\" } ], "
        "\"lines\": [ { \"line\": 1, \"to\": \"21\" }, { \"line\": 2, \"to\": \"22\" }, { \"line\": 3, \"to\": \"23\" }, { \"line\": 4, \"to\": \"24\" } ]");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 400.0);
    SC_EXPECT(r->Debrief().find("by line") != std::string::npos);
    SC_EXPECT(r->DesignationsMade() >= 1);
}

SC_TEST("post: the covered unit warned («Воздух», ПТ-2 333) by the squad leader once a hostile is within the warning range") {
    std::unique_ptr<ScenarioRunner> r = PostBattery();
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 300.0);
    SC_EXPECT(r->CoveredWarnedS() >= 0.0);
    SC_EXPECT(LogHas(*r, "covered net", "333"));
    // The debrief's ledger (14.6) has the raid from the truth: in reach before the post's picture showed it, warned after.
    const std::vector<ScenarioRunner::CoveredRaid>& raids = r->CoveredRaids();
    SC_EXPECT(!raids.empty());
    if (!raids.empty()) {
        std::printf("    the raid within reach of the troops at %.0f s, warned at %.0f s\n", raids[0].inside_s, raids[0].warned_s);
        SC_EXPECT(raids[0].inside_s >= 0.0 && raids[0].warned_s >= raids[0].inside_s);
    }
}

SC_TEST("post (18.3): told the enemy strikes again soon after, the NPC commander holds the covered troops' all clear that long") {
    std::unique_ptr<ScenarioRunner> r = PostBattery();
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(!r->RegimentTellsReturns(0.0, 5.0));
    r->SetCoveredHold(100.0);  // the raid is past by about 440 s and the session over at 600
    SC_EXPECT(r->CoveredHoldS() == 100.0);
    bool warned = false, cleared = false;
    double clear_s = -1.0;
    while (r->Time() < 2400.0 && !r->Finished() && !cleared) {
        r->Step(0.1);
        warned = warned || r->CoveredWarnedS() >= 0.0;
        if (warned && r->CoveredWarnedS() < 0.0) {  // the all clear given
            cleared = true;
            clear_s = r->Time();
        } else {
            if (r->CoveredClearS() >= 0.0 && r->CoveredWarnedS() >= 0.0) SC_EXPECT(r->Time() - r->CoveredClearS() < 100.0 + 1.0);
        }
    }
    SC_EXPECT(warned && cleared);
    if (cleared) {
        std::printf("    the all clear at %.0f s, the picture clear since %.0f s\n", clear_s, r->CoveredClearS());
        SC_EXPECT(r->CoveredClearS() >= 0.0 && clear_s - r->CoveredClearS() >= 100.0 - 0.2);
        SC_EXPECT(LogHas(*r, "covered net", "Отбой") || LogHas(*r, "covered net", "all clear"));
    }
}

SC_TEST("post: a line rings; the NPC commander raises its lever and hears the call") {
    std::unique_ptr<ScenarioRunner> r =
        PostBattery("\"lines\": [ { \"line\": 2, \"to\": \"regiment\", \"to_name\": \"the regiment's post\", \"calls\": [ { \"at_s\": 20, \"text\": \"Рябина, я Тополь: проверка связи.\" } ] } ]");
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 21.0);
    SC_EXPECT(r->Console().equipment.GetInput("line2_call"));
    Steps(*r, 10.0);
    SC_EXPECT(!r->Console().equipment.GetInput("line2_call") && LogHas(*r, "line 2", "проверка связи", "battery_commander"));
}

SC_TEST("osa: at К бою the deputy and the operators report «Первый (второй, третий) готов» as each takes up his drill") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/osa_crew_practice.json", kData, def, console, &e));
    ScenarioRunner r(std::move(def), std::move(console));
    Steps(r, 240.0);
    const std::string d = r.Debrief();
    SC_EXPECT(d.find("Первый готов") != std::string::npos && d.find("Второй готов") != std::string::npos &&
              d.find("Третий готов") != std::string::npos);
}

SC_TEST("post: the battery reported ready to the regiment on the R-111 once its communications and its launchers are ready") {
    std::unique_ptr<ScenarioRunner> r = PostBattery();
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 300.0);
    SC_EXPECT(LogHas(*r, "regiment net", "к бою готова"));
}

SC_TEST("post: the orders menu's orders on the nets are greyed with the reason when the commander cannot talk on the net") {
    std::unique_ptr<ScenarioRunner> r = PostBattery();
    SC_EXPECT(r != nullptr);
    if (!r) return;
    SC_EXPECT(r->TakeSeat("battery_commander", "Player"));
    Steps(*r, 2.0);
    SC_EXPECT(r->CheckOrder("order_battery_spare").can);
    r->PlayerSet("rtk1.channel", 0);
    Steps(*r, 0.2);
    const ScenarioRunner::OrderCheck c = r->CheckOrder("order_battery_spare");
    SC_EXPECT(!c.can && c.reason_en.find("РТК-1") != std::string::npos);
    SC_EXPECT(!r->GiveCrewOrder("order_battery_spare"));
    r->PlayerSet("rtk1.channel", 4);
    Steps(*r, 0.2);
    SC_EXPECT(r->GiveCrewOrder("order_battery_spare") && r->Nets()->Current("battery") == 2);
}

SC_TEST("post: the regiment's ПТ-1 group held on cue goes out on its net when called; the NPC commander answers 707 with the readiness") {
    const std::string base = ReadFile(kData + "/scenarios/pu12m_battery.json");
    const std::string from = "\"commands\": [ { \"at_s\": 5, \"code\": 10 } ]";
    SC_EXPECT(base.find(from) != std::string::npos);
    auto with = [&](const std::string& commands) { return ReplaceOnce(base, from, "\"commands\": [ " + commands + " ]"); };
    // Refused as it loads: a group not in the talk tables, one the radio data orders, a time on a cued one, code and group.
    auto refused = [&](const std::string& commands, const std::string& expect) {
        ScenarioDef def;
        ConsoleData console;
        std::string e;
        const bool ok = LoadScenario(with(commands), kData, def, console, &e);
        if (ok || e.find(expect) == std::string::npos) std::printf("    error: %s\n", e.c_str());
        return !ok && e.find(expect) != std::string::npos;
    };
    SC_EXPECT(refused("{ \"at_s\": 5, \"group\": \"999\" }", "not in the radio data's talk tables"));
    SC_EXPECT(refused("{ \"at_s\": 5, \"group\": \"611\" }", "ordered by the radio data"));
    SC_EXPECT(refused("{ \"at_s\": 5, \"group\": \"707\", \"on_cue\": true }", "held on cue has no time"));
    SC_EXPECT(refused("{ \"at_s\": 5, \"code\": 10, \"group\": \"143\" }", "one of them"));
    SC_EXPECT(refused("{ \"at_s\": 5, \"code\": 10 }, { \"at_s\": 2, \"group\": \"143\" }", "in time order"));
    // The NPC commander: reported ready once; asked again by 707, he reports again.
    std::unique_ptr<ScenarioRunner> r = LoadText(with("{ \"at_s\": 5, \"code\": 10 }, { \"group\": \"707\", \"on_cue\": true }"));
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 300.0);
    auto reports = [&]() {  // the debrief's log keeps every one (the radio log only its latest lines)
        int n = 0;
        for (const DebriefEntry& d : r->Log().Entries()) n += d.what == "regiment" && d.detail.find("к бою готова") != std::string::npos ? 1 : 0;
        return n;
    };
    const int before = reports();
    SC_EXPECT(before == 1 && !LogHas(*r, "regiment net", "707"));  // held: not said at any time
    SC_EXPECT(r->ReleaseRegimentCommand("707"));
    SC_EXPECT(!r->ReleaseRegimentCommand("707"));  // once
    Steps(*r, 2.0);
    SC_EXPECT(LogHas(*r, "regiment net", "Рябина, я Тополь: 707. Приём.", "battery_commander"));
    bool heard = false;
    for (const ScenarioRunner::GroupHeard& g : r->GroupsHeard()) {
        for (const std::string& s : g.ears) heard = heard || (g.code == "707" && s == "battery_commander");
    }
    SC_EXPECT(heard);
    SC_EXPECT(reports() == before + 1);
}

SC_TEST("osa: the commander hears the PU-12's designation only with his A-1 on Р-123; a player reports ready and reads it back from the crew menu") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/school_commander.json", kData, def, console, &e));  // A-1 on ВС, headset off
    ScenarioRunner r(std::move(def), std::move(console));
    SC_EXPECT(r.TakeSeat("commander", "Player"));
    r.SeatSet("commander", "headset.commander", 1);
    const std::vector<std::string> said = r.PlayerRadioReports("commander");
    SC_EXPECT(said.size() == 5 && said[0] == "report_ready" && said[1] == "readback" && said[2] == "report_arm_attack" &&
              said[3] == "request_tzm" && said[4] == "request_fuel");  // the TZM and the fuel truck asked for (G9)
    SC_EXPECT(r.PlayerRadioReports("senior_operator").empty());
    SC_EXPECT(r.ReleaseTarget("d1"));
    Steps(r, 150.0);
    SC_EXPECT(r.DesignationsHeardCount() == 0);  // on ВС: the net is not in his ears
    SC_EXPECT(!r.PlayerSay("commander", "readback") && r.LastRefusal().find("no target") != std::string::npos);
    SC_EXPECT(!r.PlayerSay("commander", "report_ready"));  // nor his readiness
    r.SeatSet("commander", "intercom.a1", 2);  // Р-123
    Steps(r, 150.0);
    SC_EXPECT(r.ReportWords("commander", "report_ready").first == "21 к бою готов, каналы 2, ракет 6!");
    SC_EXPECT(!r.PlayerSay("commander", "report_ready"));  // his chest switch at ПРМ: nothing goes out (7.8)
    r.SeatSet("commander", "radio.chest", 1);              // held at ПРД to talk
    SC_EXPECT(r.PlayerSay("commander", "report_ready"));
    SC_EXPECT(r.DesignationsHeardCount() >= 1);
    const std::pair<std::string, std::string> w = r.ReportWords("commander", "readback");
    SC_EXPECT(w.first.find("10, я 21: цель ") != std::string::npos && w.first.find("…") == std::string::npos);
    SC_EXPECT(r.PlayerSay("commander", "readback"));
    SC_EXPECT(!r.ReportsMade().empty() && r.ReportsMade().back().callout == "readback");
    r.SeatSet("commander", "intercom.a1", 1);  // back to ВС: off the net
    Steps(r, 1.0);
    SC_EXPECT(!r.PlayerSay("commander", "readback") && r.LastRefusal().find("Р-123") != std::string::npos);
}

SC_TEST("link: the post's order to the spare reaches the Osa on its net; its NPC commander turns his set; read-backs reach the post") {
    std::string e;
    std::unique_ptr<BatteryLink> link = LoadBatteryLinkFile(kData + "/scenarios/battery_link_practice.json", kData, &e);
    SC_EXPECT(link != nullptr);
    if (!link) return;
    for (int i = 0; i < 600; ++i) link->Step(0.1);
    SC_EXPECT(link->Post().GiveCrewOrder("order_battery_spare"));
    for (int i = 0; i < 300; ++i) link->Step(0.1);
    SC_EXPECT(link->Post().Nets()->Current("battery") == 2);
    SC_EXPECT(link->Osa().Console().panel.Get("radio.left.preset") == 1 || link->Osa().Console().panel.Get("radio.right.preset") == 1);
    link->RunToEnd(0.1, 900.0);
    SC_EXPECT(link->Post().ReadbacksHeard() >= 1);
}

namespace {
bool AnyLatin(const std::vector<std::string>& lines) {
    for (const std::string& l : lines) {
        for (char c : l) {
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return true;
        }
    }
    return false;
}
bool HasLine(const std::vector<std::string>& lines, const std::string& text) {
    for (const std::string& l : lines) {
        if (l.find(text) != std::string::npos) return true;
    }
    return false;
}
}  // namespace

SC_TEST("documents: the radio data on their form and the talk tables, typed in Russian as issued") {
    std::unique_ptr<ScenarioRunner> r = PostBattery();
    SC_EXPECT(r != nullptr);
    if (!r) return;
    const std::vector<std::string> rd = r->DocumentText("radio_data");
    for (const std::string& l : rd) std::printf("    | %s\n", l.c_str());
    SC_EXPECT(!rd.empty() && rd.front() == "РАДИОДАННЫЕ");
    // each net: its frequencies by number with the decimal comma, the call signs, the mode (rrs_1986)
    SC_EXPECT(HasLine(rd, "Радиосеть управления батареей") && HasLine(rd, "№ 1 — 44,000; № 2 — 42,200 МГц"));
    SC_EXPECT(HasLine(rd, "позывные: свой — 10 (главная)") && HasLine(rd, "позывные: свой — Рябина; главная — Тополь"));
    SC_EXPECT(HasLine(rd, "вид связи: телефония"));
    SC_EXPECT(!AnyLatin(rd));
    const std::vector<std::string> tt = r->DocumentText("talk_tables");
    SC_EXPECT(HasLine(tt, "ПЕРЕГОВОРНАЯ ТАБЛИЦА ПТ-1") && HasLine(tt, "143 — Готовность номер один"));
    SC_EXPECT(HasLine(tt, "ТАБЛИЦА СИГНАЛОВ ПТ-2") && HasLine(tt, "333 — «Воздух» — зелёная ракета"));
    SC_EXPECT(!AnyLatin(tt));
    SC_EXPECT(r->DocumentText("nothing").empty());
}

SC_TEST("plotter: he calls each new target to the commander aloud (art. 23); the NPC commander has it from his call") {
    std::string t = ReadFile(kData + "/scenarios/pu12m_deploy.json");
    t = ReplaceOnce(t, "\"inputs\": { \"vehicle_stopped\": true }", "\"inputs\": { \"vehicle_stopped\": true }, \"readiness\": \"deployed\"");
    // an NPC plotter: each new target called as he writes it
    std::unique_ptr<ScenarioRunner> r = LoadText(t);
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 90.0);
    SC_EXPECT(!r->Board()->Marks().empty() && r->PlotReportsMade() >= 1);
    bool called = false;
    for (const SpokenCallout& s : r->Callouts()->Log()) called = called || (s.id == "plot_new" && s.ru.find("Новая цель ") == 0);
    SC_EXPECT(called);
    if (!r->Board()->Marks().empty()) SC_EXPECT(r->BoardTargetToldS(r->Board()->Marks().front().target_id) >= 0.0);
    // a player plotter: his report waits for him, filled in; said, the commander has it
    std::unique_ptr<ScenarioRunner> q = LoadText(t);
    SC_EXPECT(q != nullptr);
    if (!q) return;
    SC_EXPECT(q->TakeSeat("operator", "Player"));
    for (int i = 0; i < 1800 && q->Post()->Heard().empty(); ++i) q->Step(0.1);
    SC_EXPECT(!q->Post()->Heard().empty());
    if (q->Post()->Heard().empty()) return;
    const CommandPost::AirReport h = q->Post()->Heard().front();
    SC_EXPECT(q->PlayerPlotAt(h.number, h.contact.position.x, h.contact.position.y, 200000.0 / 0.17).ok);
    Steps(*q, 1.0);
    char n[8];
    std::snprintf(n, sizeof(n), "%04d", h.number);
    SC_EXPECT(q->Console().equipment.GetInput("plot_report_waiting"));
    SC_EXPECT(q->ReportWords("operator", "plot_new").first.find(std::string("Новая цель ") + n) == 0);
    SC_EXPECT(q->BoardTargetToldS(h.contact.target_id) < 0.0);
    SC_EXPECT(q->PlayerSay("operator", "plot_new"));
    SC_EXPECT(q->BoardTargetToldS(h.contact.target_id) >= 0.0);
    SC_EXPECT(!q->PlayerSay("operator", "plot_lost"));  // nothing of that kind to report
    // left unsaid past plot_stale_s, a report is missed and the debrief says so
    std::unique_ptr<ScenarioRunner> u = LoadText(t);
    SC_EXPECT(u != nullptr);
    if (!u) return;
    SC_EXPECT(u->TakeSeat("operator", "Player"));
    for (int i = 0; i < 1800 && u->Post()->Heard().empty(); ++i) u->Step(0.1);
    if (u->Post()->Heard().empty()) return;
    const CommandPost::AirReport g = u->Post()->Heard().front();
    u->PlayerPlotAt(g.number, g.contact.position.x, g.contact.position.y, 200000.0 / 0.17);
    Steps(*u, 130.0);
    SC_EXPECT(u->PlotReportsMissed() >= 1 && u->Debrief().find("not reported to the commander") != std::string::npos);
}

SC_TEST("plotter: reading the board as it is written (each mark once), he calls a target new once, its turn, and lost once its marks stop") {
    std::string t = ReadFile(kData + "/scenarios/pu12m_deploy.json");
    t = ReplaceOnce(t, "\"inputs\": { \"vehicle_stopped\": true }", "\"inputs\": { \"vehicle_stopped\": true }, \"readiness\": \"deployed\"");
    // south to 50 km out, then east: a turn on the board; past its last point far out it leaves, its marks stop
    t = ReplaceOnce(t, "\"waypoints\": [ { \"east_m\": 5000, \"north_m\": -60000, \"up_m\": 2000 } ]",
                    "\"waypoints\": [ { \"east_m\": 5000, \"north_m\": 50000, \"up_m\": 2000 }, { \"east_m\": 60000, \"north_m\": 50000, \"up_m\": 2000 } ]");
    t = ReplaceOnce(t, "\"end\": { \"time_limit_s\": 1500 }", "\"end\": { \"time_limit_s\": 1500, \"when_targets_gone\": false }");
    std::unique_ptr<ScenarioRunner> r = LoadText(t);
    SC_EXPECT(r != nullptr);
    if (!r) return;
    Steps(*r, 1450.0);
    int number = 0;
    double last_s = -1.0;
    for (const BoardMark& m : r->Board()->Marks()) {
        if (m.target_id != "t1") continue;
        number = m.number;
        last_s = std::max(last_s, m.time_s);
    }
    SC_EXPECT(number > 0 && last_s > 0.0 && r->Time() - last_s > 180.0);  // its marks stopped more than plot_lost_s ago
    char n[8];
    std::snprintf(n, sizeof(n), "%04d", number);
    int news = 0, turns = 0, losts = 0;
    for (const SpokenCallout& s : r->Callouts()->Log()) {
        if (s.ru.find(n) == std::string::npos) continue;
        news += s.id == "plot_new" ? 1 : 0;
        turns += s.id == "plot_turn" ? 1 : 0;
        losts += s.id == "plot_lost" ? 1 : 0;
    }
    std::printf("    target %s: new %d, turned %d, lost %d (last mark at %.0f s)\n", n, news, turns, losts, last_s);
    SC_EXPECT(news == 1 && turns >= 1 && losts == 1);
}

SC_TEST("march: the battery's orders go by flags on the march; radio again once it repels an attack (voenizdat_osa_1991)") {
    ScenarioDef def;
    ConsoleData console;
    std::string e;
    SC_EXPECT(LoadScenarioFile(kData + "/scenarios/osa_mission_march.json", kData, def, console, &e));
    ScenarioRunner r(std::move(def), std::move(console));
    Steps(r, 60.0);
    SC_EXPECT(LogHas(r, "flag signals", "form the column") && !LogHas(r, "battery net", "form the column"));
    SC_EXPECT(LogHas(r, "flag signals", "form the column", "driver"));  // the column sees the signal
    // the raid: the battery stops to fight; its order goes by radio (fire control while repelling an attack)
    bool flags = false, radio = false;
    for (int i = 0; i < 15000 && !r.Finished() && !(flags || radio); ++i) {
        r.Step(0.1);
        flags = LogHas(r, "flag signals", "short halt");
        radio = LogHas(r, "battery net", "short halt");
    }
    SC_EXPECT(radio && !flags);
}
