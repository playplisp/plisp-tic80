;; title:   p'lisp demo
;; author:  p'lisp
;; desc:    Clojure on TIC-80. Arrows move, Z throws sparks.
;; license: MIT License
;; version: 0.1
;; script:  plisp

(def state (atom {:x 120 :y 80 :t 0 :sparks []}))

(defn spark [x y]
  {:x x :y y
   :dx (- (rand-int 9) 4)
   :dy (- (rand-int 5) 7)
   :c (+ 2 (rand-int 10))
   :life (+ 20 (rand-int 20))})

(defn fly [s]
  (-> s
      (update :x + (:dx s))
      (update :y + (:dy s))
      (update :dy inc)
      (update :life dec)))

(defn move [st]
  (cond-> st
    (btn 0) (update :y - 2)
    (btn 1) (update :y + 2)
    (btn 2) (update :x - 2)
    (btn 3) (update :x + 2)))

(defn emit [{:keys [x y t] :as st}]
  (let [n (cond (btn 4) 8 (zero? (rem t 4)) 1 :else 0)]
    (update st :sparks into (repeatedly n #(spark x y)))))

(defn tick [st]
  (-> st
      move
      emit
      (update :sparks #(->> % (map fly) (filter (comp pos? :life)) vec))
      (update :t inc)))

(defn draw [{:keys [x y t sparks]}]
  (cls 0)
  (doseq [i (range 16)] (rect (* i 15) 0 15 3 i))
  (tprint "(hello 'tic-80)" 78 12 12)
  (tprint "p'lisp: Clojure for tiny places" 34 22 13 false 1 true)
  (doseq [{:keys [x y c]} sparks] (circ x y 1 c))
  (circ x y (+ 5 (rem (quot t 8) 2)) 6)
  (circb x y 8 5)
  (tprint (str (count sparks) " sparks") 4 128 14 false 1 true))

(defn TIC []
  (draw (swap! state tick)))
