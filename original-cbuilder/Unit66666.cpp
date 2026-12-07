//---------------------------------------------------------------------------

#include <vcl.h>
#pragma hdrstop

#include "Unit66666.h"
//---------------------------------------------------------------------------
#pragma package(smart_init)
#pragma resource "*.dfm"
TForm21 *Form21;
//---------------------------------------------------------------------------
__fastcall TForm21::TForm21(TComponent* Owner)
	: TForm(Owner)
{
}
//---------------------------------------------------------------------------
void __fastcall TForm21::Button1Click(TObject *Sender)
{

 float T, m0, P0;
    float L, f, R;
    float K, ro;
    float P1, P2, P;

    T = StrToFloat(Edit1->Text);
    m0 = StrToFloat(Edit2->Text);
    P0 = StrToFloat(Edit3->Text);

    L = StrToFloat(Edit5->Text);
    f = StrToFloat(Edit6->Text);
	R = StrToFloat(Edit7->Text);

	if (T<0 || m0<0 || P0<0 || L<0 || f<0 || R<0)
	{
	ShowMessage("oshibka");
	 return;
	}

    if (RadioButton1->Checked)
    {
        K = 0.98;
        ro = 0.8;
    }
    else if (RadioButton2->Checked)
    {
        K = 0.85;
        ro = 0.51;
    }
    else
    {
        ShowMessage("Vyberite tip gruza!");
        return;
    }

    P1 = (4.0 / 3.0 * f + L) * 3.14159 * R * R * ro * K;

    P2 = m0 * P0 - T;

    if (P1 < P2)
        P = P1;
    else
		P = P2;
    Edit4->Text = FloatToStr(P);
}
//---------------------------------------------------------------------------
void __fastcall TForm21::Button2Click(TObject *Sender)
{
Edit1->Text="";
Edit2->Text="";
Edit3->Text="";
Edit4->Text="";
Edit5->Text="";
Edit6->Text="";
Edit7->Text="";
}
//---------------------------------------------------------------------------

