#pragma once
#include "SimCoreIncludes.h"

// Every actionable line comes from FieldParty::Choices. Page switches are local,
// use the same rows for drawing and accepting input, and never send an order.
struct FSimFieldBook
{
	using A = simcore::FieldAct;
	struct FRow
	{
		FString Label;
		A Act;
		int32 Target = -1;
	};
	TArray<FRow> Rows;
	FString Title;
	int32 Page = 0;

	static FString Words(const std::string& Phrase) { return FString(UTF8_TO_TCHAR(Phrase.c_str())); }
	static int32 Group(A Act)
	{
		switch (Act)
		{
		case A::Relief: case A::Call: case A::Unload: case A::Request: return 2;
		case A::Watch: case A::Rest: case A::Dominoes: case A::Sticks: return 3;
		case A::Return: return 0;
		default: return 1;
		}
	}
	static FString Name(const simcore::FieldChoice& Option)
	{
		switch (Option.act)
		{
		case A::Relief: return Option.label.find("replacement")!=std::string::npos ? TEXT("Countersign replacement timber") : TEXT("Call the other crew to sign");
		case A::Sticks: return TEXT("Matches");
		case A::Dominoes: return TEXT("Block dominoes");
		case A::PostFirst: return TEXT("Brief for the post first");
		case A::PitFirst: return TEXT("Brief for the dugout first");
		case A::Request: return TEXT("Request excavator and operator");
		case A::Enter: return TEXT("Walk down into the dugout");
		default: return Words(Option.label);
		}
	}
	explicit FSimFieldBook(const simcore::FieldParty& F, int32 Requested, const simcore::ScenarioRunner* Unit=nullptr,
		const std::string& Seat={})
	{
		const auto Options=F.Choices();
		const bool bOfficer=Unit && Seat==Unit->Cmdr();
		const bool bLeader=bOfficer || Seat=="deputy_commander";
		const bool bNotReleased=F.issue || F.directive.empty() || F.directive=="Await orders";
		const bool bInspect=F.directive=="Inspect existing cover only";
		auto Add=[&](const simcore::FieldChoice& Option) { Rows.Add(FRow{Name(Option),Option.act}); };
		auto Link=[&](const TCHAR* Text,int32 To) { Rows.Add(FRow{Text,A::Pause,To}); };
		if (!F.Active() || F.task!=A::Pause || !F.site.priority || F.shaken_s>0.)
		{
			Title=F.rhythm.Active() ? (F.rhythm.Lift() ? TEXT("Lift and lower") : TEXT("Hammer in turn")) :
				!F.Active() ? (F.site.marked ? TEXT("Return to camp") : TEXT("Choose a site")) :
				F.Playing() ? (F.task==A::Dominoes ? TEXT("Block dominoes") : TEXT("Matches")) :
				F.shaken_s>0. ? TEXT("Regroup") : !F.site.priority ? TEXT("At the map case") : TEXT("On duty");
			if (F.campaign && !F.Active()) Title=TEXT("Orders and duty");
			if (F.campaign && !F.Active() && Unit && Unit->NapAvailable(Seat))
				Rows.Add(FRow{TEXT("Nap in seat / 25 min at most"),A::Nap});
			for (const auto& Opt:Options)
			{
				if (F.campaign && !F.Active())
				{
					if ((Opt.act==A::Left || Opt.act==A::Right || Opt.act==A::Ahead) && (!bLeader || bNotReleased || bInspect)) continue;
					if ((Opt.act==A::Abandon || Opt.act==A::Confirm || Opt.act==A::Directive) && !bOfficer) continue;
					if (Opt.act==A::Rejoin && bNotReleased) continue;
				}
				if (F.Active() && !F.site.priority && F.task==A::Pause && Group(Opt.act)==3) continue;
				Add(Opt);
			}
			return;
		}
		Page=Requested;
		if (Page)
		{
			Title=Page==1 ? TEXT("Work detail") : Page==2 ? TEXT("Transport & stores") : (F.campaign && !F.off_watch ? TEXT("Duty roster") : TEXT("Off watch"));
			for (const auto& Opt:Options) if (Group(Opt.act)==Page)
			{
				if (F.campaign && !F.off_watch && Opt.act==A::Rest) continue;
				Add(Opt);
			}
			Link(TEXT("Back to the work sheet"),0);
			return;
		}
		Title=F.place==4 ? TEXT("In the dugout") : TEXT("Work sheet");
		// Offer a single next step. The detail still chooses the order of jobs.
		int32 Best=0, Pick=-1;
		bool bWork=false;
		for (int32 I=0;I<int32(Options.size());++I)
		{
			const A Act=Options[I].act;
			const int32 GroupId=Group(Act);
			if (F.campaign && !F.off_watch && Act==A::Rest) continue;
			if (GroupId==1) bWork=true;
			const int32 Rank=Act==A::Clear ? 10 : Act==A::Unload || Act==A::Machine ? 9 :
				Act==A::Relief || Act==A::Request || Act==A::Call ? 8 :
				Act==A::Rest && F.place==4 ? 7 : GroupId==1 ? 5 : 0;
			if (Rank>Best) { Best=Rank; Pick=I; }
		}
		if (Pick>=0) Add(Options[Pick]);
		if (bWork || F.site.priority) Link(TEXT("Work detail"),1);
		Link(TEXT("Transport & stores"),2);
		Link(F.campaign && !F.off_watch ? TEXT("Duty roster") : TEXT("Off watch"),3);
		for (const auto& Opt:Options) if (Opt.act==A::Return) Add(Opt);
	}
};
