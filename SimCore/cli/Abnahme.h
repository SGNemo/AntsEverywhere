// antsim abnahme: die 17 Abnahmetests aus dem Studien-Dokument (Abschnitt "Abnahme: Tests und letzte Stellwerte").
// Jeder Test baut seinen Versuch auf, rechnet und vergleicht mit dem Soll. Was mangels Funktion noch nicht
// messbar ist (Schalter des Moduls aus oder Messung noch nicht gebaut), meldet er als "fehlt", nie als bestanden.
#pragma once

int Abnahme(int argc, char** argv);
