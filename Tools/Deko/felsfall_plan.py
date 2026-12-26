# Felswand aus einem Scan (rock_face_01). Je Stück: in x spiegeln, Maß je Achse, Drehung um z (Grad), Verschiebung (cm), Dreiecke
WAND = [dict(spiegeln=True, mass=(1.06, .60, .95), dreh=0, ort=(-.10, -.62, -.52), dreiecke=130000),
        # Rückseite: derselbe Scan, gedreht und in einen Kasten (x, y, z) eingepasst. Dahinter bleiben rund 3 mm Erde bis zur Scheibe
        dict(spiegeln=False, mass=(1, 1, 1), dreh=180, ort=(0, 0, 0), kasten=((-3.15, 2.26), (1.00, 1.32), (-1.0, 2.54)), dreiecke=36000)]      # der Überhang liegt über dem Becken
# Start, Breite, Zahl der Bahnen, Wassermenge (cm³/s), Haftung, Zusammenhalt (Oberflächenspannung)
WASSER = [((.14, .96, 3.2), .34, 26, .95, 1.0, 1.6), ((.55, .96, 3.2), .30, 26, 1.15, 1.0, 1.6), ((.86, .90, 3.2), .14, 14, .40, 1.0, 1.6),
          ((-.30, .95, 3.2), .14, 14, .24, 1.4, 1.4), ((.36, .96, 3.2), 1.5, 40, .45, 1.6, .3)]
