#include "SimLiveMap.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSimLiveMapTest, "SAM3D.Views.LiveMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FSimLiveMapTest::RunTest(const FString& Parameters)
{
	using V = FVector2D;
	FSimLiveMap M;
	M.Extent=V(1440,850);
	M.bFit=false;
	M.Lens.Origin=M.Extent*.5;
	M.Lens.Centre=V(36000.,58000.);
	const V Mouse(304.,403.);
	const V Original=M.Lens.World(Mouse);
	M.Lens.Zoom(Mouse,.72);
	TestTrue(TEXT("Zoom anchored under pointer"),M.Lens.Screen(Original).Equals(Mouse,1.e-6));
	M.Lens.Pan(V(37.,-100.));
	TestTrue(TEXT("Drag follows pointer"),M.Lens.Screen(Original).Equals(Mouse+V(37.,-100.),1.e-6));
	TestTrue(TEXT("North is up"),M.Lens.Screen(Original+V(0.,90.)).Y<M.Lens.Screen(Original).Y);
	TestTrue(TEXT("East is right"),M.Lens.Screen(Original+V(90.,0.)).X>M.Lens.Screen(Original).X);
	auto Mark=[&](const FString& Key,bool Friend,FSimLiveMap::EKind Kind)
	{
		M.ByKey.Add(Key,M.Marks.Num());
		M.Marks.Add({Key,Key,TEXT("Test"),Kind,Friend,M.Lens.Centre,0.,0.,0.});
	};
	Mark(TEXT("1"),true,FSimLiveMap::EKind::Ground);
	Mark(TEXT("2"),true,FSimLiveMap::EKind::Ground);
	Mark(TEXT("3"),false,FSimLiveMap::EKind::Ground);
	Mark(TEXT("4"),false,FSimLiveMap::EKind::Missile);
	M.Layout();
	TestEqual(TEXT("Separate sides and flights"),M.Hits.Num(),3);
	TSet<FString> Seen;
	for (int32 I=0;I<4;++I) { M.SelectAt(M.Lens.Origin); M.Layout(); Seen.Add(M.Selected); }
	TestEqual(TEXT("All overlapping members selectable"),Seen.Num(),4);
	M.Action(9);
	M.Action(3);
	M.Layout();
	TestTrue(TEXT("Filtered selection and follow cleared"),M.Selected.IsEmpty() && !M.bFollow);
	M.bAll=false; M.Action(3); M.Layout();
	TestEqual(TEXT("Friendly-only excludes hostile units and missiles"),M.Hits.Num(),1);
	M.Action(6);
	M.SelectAt(Mouse);
	M.SelectAt(Mouse+V(3.,4.));
	TestTrue(TEXT("Ruler uses world metres"),FMath::Abs((M.B-M.A).Size()-5.*M.Lens.Mpp)<1.e-5);
	M.Action(6);
	M.bAll=true; M.Action(7); M.Layout();
	const double First=M.Lens.Mpp;
	M.Marks.Last().At+=V(140000.,82000.);
	M.Now=3.; M.Layout();
	TestTrue(TEXT("Late arrival expands the overview"),M.Lens.Mpp>First && M.bAutoFit);
	for (const auto& P:M.Marks)
	{
		const V Pt=M.Lens.Screen(P.At);
		TestTrue(TEXT("Later arrivals and initial units fit"),Pt.X>0 && Pt.X<M.Extent.X && Pt.Y>70 && Pt.Y<M.Extent.Y-40);
	}
	const double Wide=M.Lens.Mpp;
	M.Marks.Last().At=M.Marks[0].At; M.Now=6.; M.Layout();
	TestEqual(TEXT("No pumping on removal"),M.Lens.Mpp,Wide);
	M.Action(8); M.Now=9.; M.Layout();
	TestTrue(TEXT("Home releases auto fit"),!M.bAutoFit && M.Lens.Mpp<=10.);
	return true;
}
#endif
